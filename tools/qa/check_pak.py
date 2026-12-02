"""Validate a one-bank Controller Pak and compare saved note payloads across runs.

Reads test files only. JSON reports contain structural facts and hashes, never
the save payload. The format is Nintendo's standard 32 KiB .mpk layout.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path


def inspect(path: Path) -> dict:
    data = path.read_bytes()
    if len(data) != 32768:
        raise ValueError(f"Expected a one-bank 32768-byte pak, got {len(data)}")
    ident = data[0x20:0x40]
    if any(data[p:p + 32] != ident for p in (0x60, 0x80, 0xC0)):
        raise ValueError("Pak ID copies disagree")
    words = struct.unpack(">16H", ident)
    if words[14] != sum(words[:14]) & 0xFFFF or words[15] != (0xFFF2 - words[14]) & 0xFFFF:
        raise ValueError("Pak ID checksums are invalid")
    if ident[0x1A] != 1:
        raise ValueError("This check requires a one-bank pak")
    table = data[256:512]
    if table != data[512:768] or table[1] != sum(table[10:]) & 0xFF:
        raise ValueError("Inode checksum/backup is invalid")
    inodes = struct.unpack(">128H", table)
    allocated = set()
    notes = []

    def name_text(raw):
        return "".join(" " if b == 0x0F else str(b - 0x10) if 0x10 <= b <= 0x19
                       else chr(ord("A") + b - 0x1A) if 0x1A <= b <= 0x33
                       else "" if b == 0 else f"[{b:02X}]" for b in raw).rstrip()

    for slot in range(16):
        note = data[768 + slot * 32:800 + slot * 32]
        if not any(note[:6]):
            continue
        page = int.from_bytes(note[6:8], "big")
        pages = []
        while True:
            if not 5 <= page < 128 or page in allocated:
                raise ValueError(f"Note {slot} has an invalid/shared/cyclic page chain")
            allocated.add(page)
            pages.append(page)
            page = inodes[page]
            if page == 1:
                break
        payload = b"".join(data[p * 256:(p + 1) * 256] for p in pages)
        notes.append({"slot": slot, "name": name_text(note[16:32]), "pages": pages,
                      "payload_sha256": hashlib.sha256(payload).hexdigest()})
    for page in range(5, 128):
        if page not in allocated and inodes[page] != 3:
            raise ValueError(f"Unreferenced allocated page {page}")
    return {"size": len(data), "sha256": hashlib.sha256(data).hexdigest(), "notes": notes,
            "allocated_pages": len(allocated), "free_pages": 123 - len(allocated), "valid": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pak", type=Path)
    parser.add_argument("--expect-notes", type=int)
    parser.add_argument("--preserve-notes-from", type=Path)
    parser.add_argument("--unchanged-from", type=Path)
    args = parser.parse_args()
    report = inspect(args.pak)
    if args.expect_notes is not None and len(report["notes"]) != args.expect_notes:
        raise ValueError(f"Expected {args.expect_notes} notes, got {len(report['notes'])}")
    if args.preserve_notes_from:
        before = json.loads(args.preserve_notes_from.read_text())
        after = {n["name"]: n["payload_sha256"] for n in report["notes"]}
        for note in before["notes"]:
            if after.get(note["name"]) != note["payload_sha256"]:
                raise ValueError(f"Existing save note changed or disappeared: {note['name']}")
        report["previous_note_payloads_preserved"] = True
    if args.unchanged_from:
        before = json.loads(args.unchanged_from.read_text())
        if report["sha256"] != before["sha256"]:
            raise ValueError("Read-only restart changed the pak")
        report["pak_unchanged"] = True
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
