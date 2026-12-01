#!/usr/bin/env python3
"""Import a user-supplied USA ROM without changing or distributing the source.

Accepts .z64, .v64, .n64 (detected by magic, not filename), or a single-ROM
7z archive. Only the known 20 MiB USA image, optionally padded to 32 MiB
with FF bytes, is accepted. Nothing is written until its SHA-1 matches.
"""
from __future__ import annotations

import argparse
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath, PureWindowsPath
import tempfile

ROOT = Path(__file__).resolve().parents[1]
EXPECTED_SIZE = 20 * 1024 * 1024
MAX_ROM_SIZE = 32 * 1024 * 1024
MAX_ARCHIVE_SIZE = 64 * 1024 * 1024
EXPECTED_SHA1 = "e31a7567d408c890065029ba537f830765b17d94"
ROM_EXTENSIONS = {".z64", ".v64", ".n64", ".rom", ".bin"}


class ImportError(ValueError):
    """A rejected ROM or archive; no imported ROM is written."""


class BoundedBuffer:
    """py7zr writer whose payload cannot exceed the maximum ROM size."""

    def __init__(self, limit: int = MAX_ROM_SIZE):
        self.buffer = io.BytesIO()
        self.limit = limit

    def write(self, data: bytes | bytearray) -> int:
        if self.buffer.tell() + len(data) > self.limit:
            raise ImportError("Archive member exceeds the ROM size limit")
        return self.buffer.write(data)

    def read(self, size: int | None = None) -> bytes:
        return self.buffer.read(-1 if size is None else size)

    def seek(self, offset: int, whence: int = 0) -> int:
        result = self.buffer.seek(offset, whence)
        if result > self.limit:
            raise ImportError("Archive member exceeds the ROM size limit")
        return result

    def flush(self) -> None:
        pass

    def size(self) -> int:
        return len(self.buffer.getbuffer())

    def close(self) -> None:
        # py7zr closes each member; retain bytes until validation completes.
        pass


def validate_archive_member(member) -> str:
    name = member.filename
    if (not name or "\x00" in name or ":" in name or "\\" in name
            or name != PurePosixPath(name).name
            or len(PurePosixPath(name).parts) != 1
            or len(PureWindowsPath(name).parts) != 1
            or PurePosixPath(name).is_absolute()
            or name in {".", ".."}
            or not member.is_file or member.is_directory or member.is_symlink):
        raise ImportError("Archive must contain one regular ROM with a plain filename")
    if Path(name).suffix.lower() not in ROM_EXTENSIONS:
        raise ImportError("Archive member must have a ROM filename extension")
    if member.uncompressed not in {EXPECTED_SIZE, MAX_ROM_SIZE}:
        raise ImportError("Archive member must be 20 MiB or 32 MiB")
    return name


def read_rom(source: Path) -> tuple[bytes, str | None]:
    if source.suffix.lower() != ".7z":
        with source.open("rb") as handle:
            data = handle.read(MAX_ROM_SIZE + 1)
        if len(data) > MAX_ROM_SIZE:
            raise ImportError("ROM exceeds 32 MiB")
        return data, None
    if source.stat().st_size > MAX_ARCHIVE_SIZE:
        raise ImportError("Archive exceeds 64 MiB")
    try:
        import py7zr
    except ModuleNotFoundError as exc:
        raise ImportError(
            "7z input requires: python -m pip install -r tools/requirements-import.txt"
        ) from exc

    class Factory:
        def __init__(self, expected: str):
            self.expected = expected
            self.writer = BoundedBuffer()
            self.created = False

        def create(self, filename: str):
            if filename != self.expected or self.created:
                raise ImportError("Unexpected or repeated archive member")
            self.created = True
            return self.writer

    try:
        with py7zr.SevenZipFile(source, mode="r") as archive:
            if archive.needs_password():
                raise ImportError("Password-protected archives are not supported")
            members = archive.list()
            if len(members) != 1:
                raise ImportError("Archive must contain exactly one ROM")
            name = validate_archive_member(members[0])
            factory = Factory(name)
            archive.extract(targets=[name], factory=factory)
            data = factory.writer.buffer.getvalue()
            if len(data) != members[0].uncompressed:
                raise ImportError("Archive member size does not match its metadata")
    except (py7zr.exceptions.ArchiveError, py7zr.exceptions.PasswordRequired) as exc:
        raise ImportError(f"Cannot decode 7z archive: {exc}") from exc
    return data, name


def normalize_order(data: bytes) -> tuple[bytes, str]:
    if len(data) < 4 or len(data) % 4:
        raise ImportError("ROM must contain complete 32-bit words")
    magic = data[:4]
    if magic == bytes.fromhex("80371240"):
        return data, "z64 (big endian)"
    swapped = bytearray(len(data))
    if magic == bytes.fromhex("37804012"):
        swapped[0::2], swapped[1::2] = data[1::2], data[0::2]
        return bytes(swapped), "v64 (byte swapped)"
    if magic == bytes.fromhex("40123780"):
        for i in range(4):
            swapped[i::4] = data[3 - i::4]
        return bytes(swapped), "n64 (word swapped)"
    raise ImportError("Unrecognized N64 ROM header")


def prepare_rom(data: bytes) -> tuple[bytes, dict]:
    if len(data) not in {EXPECTED_SIZE, MAX_ROM_SIZE}:
        raise ImportError("ROM must be 20 MiB, or 32 MiB with FF padding")
    normalized, order = normalize_order(data)
    if len(normalized) == MAX_ROM_SIZE:
        if normalized[EXPECTED_SIZE:] != b"\xff" * (MAX_ROM_SIZE - EXPECTED_SIZE):
            raise ImportError("32 MiB input contains non-FF data after 20 MiB")
        normalized = normalized[:EXPECTED_SIZE]
    digest = hashlib.sha1(normalized).hexdigest()
    if digest != EXPECTED_SHA1:
        raise ImportError(f"Unsupported ROM SHA-1 {digest}; expected USA {EXPECTED_SHA1}")
    return normalized, {
        "input_size": len(data),
        "input_rom_sha256": hashlib.sha256(data).hexdigest(),
        "input_byte_order": order,
        "removed_ff_padding_bytes": len(data) - len(normalized),
        "output_size": len(normalized),
        "output_sha1": digest,
        "output_sha256": hashlib.sha256(normalized).hexdigest(),
    }


def atomic_write(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, prefix=".import-", delete=False) as handle:
            temporary = Path(handle.name)
            handle.write(data)
            handle.flush()
            os.fsync(handle.fileno())
        os.replace(temporary, path)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


def import_rom(source: Path, output: Path, receipt: Path) -> dict:
    source, output, receipt = source.resolve(), output.resolve(), receipt.resolve()
    if source == output or source == receipt or output == receipt:
        raise ImportError("Input, output and receipt must be different paths")
    data, member = read_rom(source)
    normalized, details = prepare_rom(data)
    details.update({"source": str(source), "archive_member": member, "output": str(output)})
    # Verify everything before touching the output, including receipt serialization.
    receipt_bytes = (json.dumps(details, indent=2) + "\n").encode()
    atomic_write(output, normalized)
    atomic_write(receipt, receipt_bytes)
    return details


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="Your ROM or single-ROM 7z archive")
    parser.add_argument("--output", type=Path, default=ROOT / "roms/ddgq.us.z64")
    parser.add_argument("--receipt", type=Path, default=ROOT / "analysis/import-receipt.json")
    args = parser.parse_args()
    try:
        details = import_rom(args.source, args.output, args.receipt)
    except (ImportError, OSError) as exc:
        parser.exit(1, f"ROM import failed: {exc}\n")
    print(f"Imported USA ROM: {details['output']}\nSHA-1: {details['output_sha1']}")
    if details["removed_ff_padding_bytes"]:
        print(f"Removed {details['removed_ff_padding_bytes']} bytes of verified FF padding")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
