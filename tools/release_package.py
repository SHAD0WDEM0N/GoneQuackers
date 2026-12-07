"""Validate Windows player packages without network access or uploads.

The GitHub publisher shares these manifest, ROM exclusion and provenance checks.
Update-capable packages must bind their manifest version to the approved tag.
"""
from __future__ import annotations
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import stat
import zipfile

REPOSITORY = "https://github.com/SHAD0WDEM0N/GoneQuackers"
PREFIX = "GoneQuackers-windows-x64/"
ROM_MAGICS = {b"\x80\x37\x12\x40", b"\x37\x80\x40\x12", b"\x40\x12\x37\x80"}
RUNTIME = {"GoinQuackersRecompiled.exe", "SDL2.dll", "dxcompiler.dll", "dxil.dll",
           "msvcp140.dll", "msvcp140_atomic_wait.dll", "vcruntime140.dll", "vcruntime140_1.dll",
           "recomplauncher.json", "recompcontrollerdb.txt", "licenses/LICENSE", "licenses/UPSTREAM.md"}


def validate_package(package: Path, tag: str) -> dict:
    if not re.fullmatch(r"v\d+\.\d+\.\d+(?:-[A-Za-z0-9.-]+)?", tag):
        raise ValueError("Use a version tag, for example v0.1.21")
    if package.name != f"GoneQuackers-windows-x64-{tag}.zip":
        raise ValueError("The version tag must match the Windows ZIP filename")
    with zipfile.ZipFile(package) as archive:
        infos = archive.infolist()
        names = [item.filename for item in infos]
        if len(names) != len(set(names)) or len(names) != len({name.casefold() for name in names}):
            raise ValueError("Duplicate archive paths")
        if sum(item.file_size for item in infos) > 256 * 1024 * 1024:
            raise ValueError("Unexpectedly large Windows player package")
        for item in infos:
            path = PurePosixPath(item.filename)
            if (not item.filename.startswith(PREFIX) or ".." in path.parts or "\\" in item.filename
                    or item.is_dir() or stat.S_ISLNK(item.external_attr >> 16)):
                raise ValueError("Unsafe archive entry: " + item.filename)
        metadata = json.loads(archive.read(PREFIX + "support/BUILD.json"))
        if (metadata.get("project") != "GoneQuackers" or metadata.get("repository") != REPOSITORY
                or metadata.get("target") != "windows-x86_64-msvc" or not metadata.get("msvc_runtime_included")):
            raise ValueError("Not a complete GoneQuackers Windows player package")
        source = metadata.get("published_source_commit", "")
        if "update_schema" in metadata and (metadata["update_schema"] != 1 or metadata.get("version") != tag[1:]):
            raise ValueError("Update manifest version/schema does not match the release tag")
        if not isinstance(source, str) or not re.fullmatch(r"[0-9a-f]{40}(?:[0-9a-f]{24})?", source):
            raise ValueError("The package needs its exact published source commit")
        hashes = metadata["files_sha256"]
        if not isinstance(hashes, dict) or not RUNTIME.issubset(hashes):
            raise ValueError("Missing player runtime or licence files")
        expected = {PREFIX + name for name in hashes} | {PREFIX + "support/BUILD.json", PREFIX + "README-Windows.txt"}
        if set(names) != expected:
            raise ValueError("Unmanifested or missing package files")
        for name in names:
            relative = name[len(PREFIX):]
            allowed = (relative in RUNTIME or relative in {"README-Windows.txt", "support/BUILD.json"}
                       or relative.startswith("assets/") and PurePosixPath(relative).suffix.lower()
                       in {".otf", ".ttf", ".svg", ".txt", ".css", ".rcss", ".ogg"})
            if not allowed:
                raise ValueError("Non-player file in package: " + relative)
            with archive.open(name) as stream:
                head = stream.read(4)
                if head in ROM_MAGICS:
                    raise ValueError("N64 ROM data in package: " + relative)
                digest = hashlib.sha256(head)
                while chunk := stream.read(1024 * 1024):
                    digest.update(chunk)
            if relative in hashes and digest.hexdigest() != hashes[relative]:
                raise ValueError("Payload hash mismatch: " + relative)
        if not any(name.startswith(PREFIX + "assets/") for name in names):
            raise ValueError("Launcher assets missing")
    digest = hashlib.sha256(package.read_bytes()).hexdigest()
    return {"tag": tag, "package": str(package.resolve()), "bytes": package.stat().st_size,
            "sha256": digest, "source_commit": source, "payloads": len(names)}
