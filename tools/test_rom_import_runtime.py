"""Exercise the built game's real ROM loader, without starting SDL or the GUI.

Supply the supported canonical ROM and optionally the original padded dump.
Fixtures, copied runtime DLLs, stored ROMs and logs stay under the ignored build
directory. No ROM data is embedded in this test or added to source control.
"""
from __future__ import annotations

import argparse
import array
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
CANONICAL_SIZE = 20 * 1024 * 1024
PADDED_SIZE = 32 * 1024 * 1024
CANONICAL_SHA1 = "e31a7567d408c890065029ba537f830765b17d94"
STORED_NAME = "ddgq.n64.us.1.0.z64"


def digest(path: Path, algorithm: str = "sha256") -> str:
    h = hashlib.new(algorithm)
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def swap_units(data: bytes, unit: str) -> bytes:
    values = array.array(unit)
    values.frombytes(data)
    values.byteswap()
    return values.tobytes()


def mutate(data: bytes, offset: int, value: int | None = None) -> bytes:
    result = bytearray(data)
    result[offset] = result[offset] ^ 1 if value is None else value
    return bytes(result)


def argument_path(path: Path, wine_paths: bool) -> str:
    absolute = path.resolve()
    return "Z:" + absolute.as_posix() if wine_paths else str(absolute)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True, help="Built game with --check-rom support")
    parser.add_argument("--canonical", type=Path, required=True, help="Supported 20 MiB big-endian ROM")
    parser.add_argument("--original", type=Path, help="Original 32 MiB FF-padded dump, if available")
    parser.add_argument("--runner", help="Wine command or wrapper; Windows/native binaries run directly")
    parser.add_argument("--redist-dir", type=Path, help="Additional MSVC runtime DLLs to stage beside the EXE")
    parser.add_argument("--work-dir", type=Path, default=ROOT / "build" / "rom-import-qa")
    parser.add_argument("--timeout", type=float, default=60, help="Timeout for each real executable invocation")
    args = parser.parse_args()

    exe = args.exe.resolve()
    canonical_source = args.canonical.resolve()
    canonical = canonical_source.read_bytes()
    if len(canonical) != CANONICAL_SIZE or hashlib.sha1(canonical).hexdigest() != CANONICAL_SHA1:
        parser.error("--canonical is not the supported 20 MiB USA ROM")
    sources = {canonical_source: digest(canonical_source)}
    if args.original:
        original_source = args.original.resolve()
        padded = original_source.read_bytes()
        sources[original_source] = digest(original_source)
        if (len(padded) != PADDED_SIZE or padded[:CANONICAL_SIZE] != canonical
                or padded[CANONICAL_SIZE:] != b"\xff" * (PADDED_SIZE - CANONICAL_SIZE)):
            parser.error("--original must be this canonical image followed by 12 MiB of FF padding")
    else:
        padded = canonical + b"\xff" * (PADDED_SIZE - CANONICAL_SIZE)

    args.work_dir.mkdir(parents=True, exist_ok=True)
    run_dir = Path(tempfile.mkdtemp(prefix="run-", dir=args.work_dir.resolve()))
    app_dir = run_dir / "app"
    app_dir.mkdir()
    staged_exe = app_dir / exe.name
    shutil.copy2(exe, staged_exe)
    for source_dir in (exe.parent, args.redist_dir):
        if source_dir:
            for dll in Path(source_dir).glob("*.dll"):
                shutil.copy2(dll, app_dir / dll.name)

    wine_paths = os.name != "nt" and exe.suffix.lower() == ".exe"
    runner = shlex.split(args.runner) if args.runner else (["wine"] if wine_paths else [])
    fixtures = [
        ("canonical_z64", canonical, True),
        ("original_ff_padded_z64", padded, True),
        ("ff_padded_v64", swap_units(padded, "H"), True),
        ("ff_padded_n64", swap_units(padded, "I"), True),
        ("payload_mutation", mutate(padded, 0x2000), False),
        ("non_ff_tail", mutate(padded, CANONICAL_SIZE + 17, 0), False),
        ("wrong_region", mutate(padded, 0x3E, ord("P")), False),
        ("wrong_revision", mutate(padded, 0x3F), False),
        ("tiny_header", canonical[:4], False),
        ("storage_write_failure", canonical, False),
    ]
    results = []
    for name, data, accepted in fixtures:
        case_dir = run_dir / name
        case_dir.mkdir()
        suffix = ".v64" if name.endswith("v64") else ".n64" if name.endswith("n64") else ".z64"
        source = case_dir / ("input" + suffix)
        source.write_bytes(data)
        before = digest(source)
        destination = case_dir / "stored"
        destination.mkdir()
        stored = destination / STORED_NAME
        if name == "storage_write_failure":
            stored.mkdir()
        command = runner + [str(staged_exe), "--check-rom",
                            argument_path(source, wine_paths), argument_path(destination, wine_paths)]
        problems = []
        try:
            process = subprocess.run(command, cwd=app_dir, stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, timeout=args.timeout, check=False)
            output = process.stdout.decode("utf-8", errors="replace")
            returncode = process.returncode
        except subprocess.TimeoutExpired as error:
            output = (error.stdout or b"").decode("utf-8", errors="replace")
            returncode = None
            problems.append("executable timed out")
        (case_dir / "runtime.log").write_text(output, encoding="utf-8")
        status_match = re.search(r"ROM validation:\s*(\w+)", output)
        status = status_match.group(1) if status_match else None
        stored_sha1 = None
        stored_size = None
        if accepted:
            if returncode != 0 or status != "Good":
                problems.append(f"valid ROM rejected (exit {returncode}, status {status})")
            if "stored size: 20971520" not in output:
                problems.append("canonical stored size was not reported")
            if not stored.is_file():
                problems.append("stored ROM file missing")
            else:
                stored_size = stored.stat().st_size
                stored_sha1 = digest(stored, "sha1")
                if stored_size != CANONICAL_SIZE or stored_sha1 != CANONICAL_SHA1:
                    problems.append("stored ROM differs from the canonical image")
        else:
            if returncode != 2:
                problems.append(f"expected a clean validation rejection (exit 2), got {returncode}")
            if name != "storage_write_failure" and stored.is_file():
                problems.append("invalid ROM was stored")
            if name != "storage_write_failure" and status in (None, "Good"):
                problems.append(f"expected ROM rejection status, got {status}")
            if name == "tiny_header" and status != "NotARom":
                problems.append(f"expected safe short-header rejection, got {status}")
            if name == "storage_write_failure" and status != "OtherError":
                problems.append(f"expected reported storage error, got {status}")
        if digest(source) != before:
            problems.append("input fixture was modified")
        result = {"case": name, "passed": not problems, "returncode": returncode,
                  "status": status, "input_sha256": before, "input_unchanged": digest(source) == before,
                  "stored_size": stored_size, "stored_sha1": stored_sha1, "problems": problems}
        results.append(result)
        print(f"{'PASS' if not problems else 'FAIL'} {name}: {status}, exit {returncode}", flush=True)
        for problem in problems:
            print(f"  {problem}", flush=True)

    unchanged = all(digest(path) == expected for path, expected in sources.items())
    report = {"executable_sha256": digest(exe), "canonical_sha1": CANONICAL_SHA1,
              "original_supplied": args.original is not None, "original_sha1": hashlib.sha1(padded).hexdigest(),
              "original_sources_unchanged": unchanged, "cases": results}
    report_path = run_dir / "report.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Original source files unchanged: {unchanged}")
    print(f"Report: {report_path}")
    return 0 if unchanged and all(result["passed"] for result in results) else 1


if __name__ == "__main__":
    sys.exit(main())
