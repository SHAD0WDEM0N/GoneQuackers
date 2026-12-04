"""Preview a validated Windows release; upload only with an explicit --publish.

This is a manually invoked maintainer tool, never a build/tag/CI hook. GitLab
authentication belongs to glab (glab auth login), not this script or the repo.
Published package bytes are immutable: a retry verifies and reuses matching files.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import subprocess
import sys
from urllib.parse import quote
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PROJECT = "89693487"
REPOSITORY = "https://gitlab.com/SHAD0WDEM0N/gonequackers"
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
        if (metadata.get("project") != "GoneQuackers" or metadata.get("repository") not in {REPOSITORY, "https://github.com/SHAD0WDEM0N/GoneQuackers"}
                or metadata.get("target") != "windows-x86_64-msvc" or not metadata.get("msvc_runtime_included")):
            raise ValueError("Not a complete GoneQuackers Windows player package")
        source = metadata.get("published_source_commit", "")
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


def api(endpoint: str, *, method="GET", fields=None, input_file=None, binary=False, missing_ok=False):
    command = ["glab", "api", "--hostname", "gitlab.com", "--method", method, endpoint]
    if input_file:
        command += ["--input", str(input_file), "--header", "Content-Type: application/octet-stream"]
    for key, value in (fields or {}).items():
        command += ["--raw-field", f"{key}={value}"]
    run = subprocess.run(command, capture_output=True)
    if run.returncode:
        # No tokens/headers are printed or accepted by this tool.
        if missing_ok and (b"HTTP 404" in run.stderr or b'"404' in run.stdout):
            return None
        raise RuntimeError(f"GitLab {method} failed for {endpoint}; check glab auth status and project permissions")
    return run.stdout if binary else json.loads(run.stdout or b"null")


def publish(plan: dict, notes: Path, title: str):
    if not shutil.which("glab"):
        raise RuntimeError("Install GitLab CLI and authenticate once with glab auth login")
    package = Path(plan["package"])
    base = f"projects/{PROJECT}"
    tag = quote(plan["tag"], safe="")
    source = plan["source_commit"]
    commit = api(f"{base}/repository/commits/{source}")
    if commit["id"] != source:
        raise ValueError("Published source commit did not resolve exactly")
    existing_tag = api(f"{base}/repository/tags/{tag}", missing_ok=True)
    if existing_tag and existing_tag["commit"]["id"] != source:
        raise ValueError("Existing tag points to different source; tags are never moved or deleted")
    release = api(f"{base}/releases/{tag}", missing_ok=True)
    if release and release["commit"]["id"] != source:
        raise ValueError("Existing release points to different source")
    if release is None:
        # Creating the release creates its new version tag at the build's source.
        release = api(f"{base}/releases", method="POST", fields={
            "tag_name": plan["tag"], "ref": source, "name": title,
            "description": notes.read_text(encoding="utf-8")})
    checksum = package.with_suffix(package.suffix + ".sha256")
    checksum.write_text(f"{plan['sha256']}  {package.name}\n", encoding="utf-8")
    for path, label, kind in [(package, f"Windows x64 — {plan['tag']}", "package"),
                              (checksum, "SHA-256 checksum", "other")]:
        endpoint = f"{base}/packages/generic/gonequackers/{tag}/{quote(path.name, safe='')}"
        remote = api(endpoint, binary=True, missing_ok=True)
        expected = path.read_bytes()
        if remote is not None and hashlib.sha256(remote).digest() != hashlib.sha256(expected).digest():
            raise ValueError("A different file already exists at this package version; refusing overwrite")
        if remote is None:
            api(endpoint, method="PUT", input_file=path)
        downloaded = api(endpoint, binary=True)
        if hashlib.sha256(downloaded).digest() != hashlib.sha256(expected).digest():
            raise RuntimeError("Uploaded package download failed its hash check")
        url = "https://gitlab.com/api/v4/" + endpoint
        links = api(f"{base}/releases/{tag}/assets/links")
        if not any(link["url"] == url for link in links):
            if any(link["name"] == label for link in links):
                raise ValueError("Release link name already has a different URL")
            api(f"{base}/releases/{tag}/assets/links", method="POST", fields={
                "name": label, "url": url, "link_type": kind, "direct_asset_path": "/" + path.name})
        print("Verified release asset:", path.name)
    print("Published:", f"{REPOSITORY}/-/releases/{tag}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", type=Path, required=True)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--notes", type=Path)
    parser.add_argument("--title")
    parser.add_argument("--publish", action="store_true", help="Upload this release only, after the owner's go-ahead")
    args = parser.parse_args(argv)
    notes = args.notes or ROOT / "releases" / (args.tag + ".md")
    if not notes.is_file() or not notes.read_text(encoding="utf-8").strip():
        raise ValueError("Provide a non-empty release notes file")
    plan = validate_package(args.package, args.tag)
    plan["notes"] = str(notes.resolve())
    plan["release_url"] = f"{REPOSITORY}/-/releases/{args.tag}"
    plan["mode"] = "PUBLISH THIS RELEASE" if args.publish else "PREVIEW — no network requests or uploads"
    print(json.dumps(plan, indent=2))
    if args.publish:
        publish(plan, notes, args.title or f"GoneQuackers {args.tag} — Windows Test Release")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, KeyError, zipfile.BadZipFile) as error:
        raise SystemExit(f"Release stopped: {error}")
