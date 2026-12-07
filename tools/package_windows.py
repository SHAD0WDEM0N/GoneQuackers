"""Package a complete Windows build and its launcher/runtime files, excluding ROMs.

The packager checks x64 PE headers, uses an explicit file allowlist and creates an
atomic zip with file hashes and source provenance. Theme/fonts are checked
against their asset lock entries. Player packages omit debug/test files;
--include-diagnostics restores support tools and symbols. It does not launch the game.
The update schema/version bind future in-place updates to this source's game version.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
# Import closure of the game, SDL, DXC/DXIL and these redistributable DLLs.
MSVC_DLLS = ("msvcp140.dll", "msvcp140_atomic_wait.dll", "vcruntime140.dll", "vcruntime140_1.dll")
ROM_MAGICS = {b"\x80\x37\x12\x40", b"\x37\x80\x40\x12", b"\x40\x12\x37\x80"}


def require_x64_pe(path: Path) -> None:
    with path.open("rb") as stream:
        header = stream.read(64)
        if len(header) != 64 or header[:2] != b"MZ":
            raise ValueError(f"Not a Windows PE executable: {path}")
        offset = struct.unpack_from("<I", header, 0x3C)[0]
        stream.seek(offset)
        pe = stream.read(26)
    if len(pe) != 26 or pe[:4] != b"PE\0\0" or struct.unpack_from("<H", pe, 4)[0] != 0x8664:
        raise ValueError(f"Not an x86-64 Windows PE file: {path}")
    if struct.unpack_from("<H", pe, 24)[0] != 0x20B:
        raise ValueError(f"Not a PE32+ image: {path}")


def git_output(*arguments: str) -> str:
    return subprocess.run(
        ["git", *arguments], cwd=ROOT, check=True, text=True,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    ).stdout.strip()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build/windows-msvc")
    parser.add_argument("--output", type=Path, default=ROOT / "out/GoneQuackers-windows-x64.zip")
    parser.add_argument("--redist-dir", type=Path, help="Official MSVC x64 runtime DLL directory")
    parser.add_argument("--source-ref", help="Published source commit corresponding to this build")
    parser.add_argument("--report", type=Path, help="Optional Markdown/text/JSON build and playtest report")
    parser.add_argument("--include-diagnostics", action="store_true", help="Include symbols, diagnostic scripts and the playtest report")
    args = parser.parse_args()
    if args.source_ref and not re.fullmatch(r"[0-9a-fA-F]{40}(?:[0-9a-fA-F]{24})?", args.source_ref):
        raise ValueError("--source-ref must be a complete published Git commit SHA")
    files: dict[str, Path] = {}
    for name in ("GoinQuackersRecompiled.exe", "SDL2.dll", "dxcompiler.dll", "dxil.dll"):
        files[name] = args.build_dir / name
    if args.include_diagnostics:
        for name in ("GoinQuackersRecompiled.pdb", "GoinQuackersRecompiled.map"):
            if (args.build_dir / name).is_file():
                files[name] = args.build_dir / name
    for name in ("recompcontrollerdb.txt", "recomplauncher.json"):
        files[name] = ROOT / name
    for name in ("LICENSE", "UPSTREAM.md"):
        files["licenses/" + name] = ROOT / name
    if args.include_diagnostics:
        for name in ("Run Vulkan Test.cmd", "Collect Windows Crash.ps1", "Diagnose Vulkan.cmd", "Diagnose D3D12.cmd"):
            files[name] = ROOT / "tools/windows" / name
    assets = ROOT / "assets"
    if not assets.is_dir():
        raise ValueError("Launcher assets are missing; run tools/bootstrap_assets.py")
    for path in sorted(assets.rglob("*")):
        if path.is_file():
            if path.name == "README.md":
                continue
            if not path.resolve().is_relative_to(assets.resolve()):
                raise ValueError(f"Asset points outside the launcher assets: {path}")
            files[path.relative_to(ROOT).as_posix()] = path
    # Missing hydrated fonts must fail here instead of producing a broken launcher.
    lock = json.loads((ROOT / "dependencies.lock.json").read_text())
    theme = lock["launcher_theme"]
    theme_path = ROOT / theme["path"]
    if (not theme_path.is_file() or theme_path.stat().st_size != theme["size"]
            or hashlib.sha256(theme_path.read_bytes()).hexdigest() != theme["sha256"]):
        raise ValueError("Launcher theme is missing or differs from dependencies.lock.json")
    for asset in lock["launcher_fonts"]:
        font = ROOT / asset["path"]
        if not font.is_file():
            raise ValueError(f"Launcher font is missing; run tools/bootstrap_assets.py: {font}")
        data = font.read_bytes()
        if len(data) != asset["size"] or hashlib.sha256(data).hexdigest() != asset["sha256"]:
            raise ValueError(f"Launcher font does not match the dependency lock: {font}")
    if args.redist_dir:
        for name in MSVC_DLLS:
            files[name] = args.redist_dir / name
    if args.report and args.include_diagnostics:
        if args.report.suffix.lower() not in {".md", ".txt", ".json"}:
            raise ValueError("--report must be Markdown, text or JSON")
        files["support/BUILD-REPORT" + args.report.suffix.lower()] = args.report
    for name, path in files.items():
        if not path.is_file():
            raise ValueError(f"Required package file is missing: {path}")
        if path.suffix.lower() in {".z64", ".v64", ".n64", ".rom", ".7z"}:
            raise ValueError(f"ROM/archive files cannot be packaged: {path}")
        with path.open("rb") as stream:
            if stream.read(4) in ROM_MAGICS:
                raise ValueError(f"N64 ROM data cannot be packaged: {path}")
        if name.endswith((".exe", ".dll")):
            require_x64_pe(path)
    hashes = {name: hashlib.sha256(path.read_bytes()).hexdigest() for name, path in sorted(files.items())}
    metadata = {
        "project": "GoneQuackers",
        "repository": "https://github.com/SHAD0WDEM0N/GoneQuackers",
        "source_commit": git_output("rev-parse", "HEAD"),
        "source_tree_dirty": bool(git_output("status", "--porcelain", "--untracked-files=no", "--ignore-submodules=all")),
        "published_source_commit": args.source_ref.lower() if args.source_ref else None,
        "target": "windows-x86_64-msvc",
        "version": re.search(r'const std::string version_string = "([^"]+)"',
                             (ROOT / "src/main/main.cpp").read_text()).group(1),
        "update_schema": 1,
        "msvc_runtime_included": bool(args.redist_dir),
        "files_sha256": hashes,
        "verification": "Packaged after compilation; see the build report for execution and gameplay evidence.",
    }
    instructions = (
        "Run GoinQuackersRecompiled.exe, press Enter/Start, choose Select Game ROM, select your supported USA ROM, then Start Game.\n"
        "Auto graphics selection prefers Vulkan on Windows and Linux; no command script is needed.\n"
        "The ROM is supplied separately and is never included in this package.\n"
        "See licenses/ for source licensing and attribution.\n"
        "Session logs are in %LOCALAPPDATA%\\GoinQuackersRecompiled\\logs (or logs/ in portable mode).\n"
        "Use Updates in the launcher for future published Windows builds, or extract a complete ZIP into a fresh folder.\n"
        "Saves/settings normally stay in %LOCALAPPDATA%\\GoinQuackersRecompiled when replacing application files.\n"
        "Portable mode uses portable.txt beside the EXE; saves/ then stays beside it. Import/Export Saves transfers all profiles in one .mpk file.\n"
    )
    if not args.redist_dir:
        instructions += "Install Microsoft's x64 Visual C++ Redistributable before running the application.\n"
    payloads = {name: path.read_bytes() for name, path in files.items()}
    payloads["support/BUILD.json"] = (json.dumps(metadata, indent=2, sort_keys=True) + "\n").encode()
    payloads["README-Windows.txt"] = instructions.encode()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temporary: Path | None = None
    try:
        with tempfile.NamedTemporaryFile(dir=args.output.parent, prefix=".windows-package-", suffix=".zip", delete=False) as stream:
            temporary = Path(stream.name)
        with zipfile.ZipFile(temporary, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
            for name, content in sorted(payloads.items()):
                info = zipfile.ZipInfo("GoneQuackers-windows-x64/" + name)
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = 0o644 << 16
                archive.writestr(info, content)
        with zipfile.ZipFile(temporary) as archive:
            if archive.testzip() is not None:
                raise ValueError("The generated zip failed its CRC check")
        os.replace(temporary, args.output)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    digest = hashlib.sha256(args.output.read_bytes()).hexdigest()
    args.output.with_suffix(args.output.suffix + ".sha256").write_text(f"{digest}  {args.output.name}\n")
    print(f"Packaged {len(payloads)} files: {args.output} ({args.output.stat().st_size:,} bytes)")
    print(f"SHA256 {digest}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        raise SystemExit(f"Packaging failed: {error}")
