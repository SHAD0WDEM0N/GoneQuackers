"""Preview a Windows release, or explicitly prepare/publish this one release.

No build/tag/CI hook invokes this script. --prepare-draft uploads to a private
draft prerelease; --publish also makes that reviewed release public. Both require
the owner's specific go-ahead. Default preview never invokes gh or the network.
The shared player-package validator also accepts pre-migration GitLab provenance.
"""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
from urllib.parse import quote
import zipfile

ROOT = Path(__file__).resolve().parents[1]
REPO = "SHAD0WDEM0N/GoneQuackers"
URL = "https://github.com/" + REPO
spec = importlib.util.spec_from_file_location("release_package_validation", Path(__file__).with_name("publish_gitlab_release.py"))
validation = importlib.util.module_from_spec(spec)
spec.loader.exec_module(validation)
validate_package = validation.validate_package


def gh(*arguments, binary=False, missing_ok=False):
    run = subprocess.run(["gh", *arguments], capture_output=True)
    if run.returncode:
        if missing_ok and (b"HTTP 404" in run.stderr or b'"404' in run.stdout):
            return None
        if b"uploads.github.com" in run.stderr and b"401" in run.stderr:
            raise RuntimeError("Asset upload authentication failed on uploads.github.com; API/git access alone is insufficient. Authenticate gh for release uploads or use an explicitly approved private build runner")
        raise RuntimeError("GitHub request failed; check gh authentication, repository permissions and the release state")
    return run.stdout if binary else run.stdout.decode().strip()


def api(endpoint, *, binary=False, missing_ok=False):
    arguments = ["api", endpoint, "--hostname", "github.com"]
    if binary:
        arguments += ["--header", "Accept: application/octet-stream"]
    result = gh(*arguments, binary=binary, missing_ok=missing_ok)
    return result if binary or result is None else json.loads(result)


def find_release(base, tag):
    # GET /releases/tags/:tag only resolves published releases. The authenticated
    # list includes drafts, which must subsequently be read by their release ID.
    for page in range(1, 101):
        releases = api(f"{base}/releases?per_page=100&page={page}")
        for release in releases:
            if release["tag_name"] == tag:
                return release
        if len(releases) < 100:
            return None
    raise RuntimeError("Release listing exceeded the supported pagination bound")


def check_tag(base, tag, source):
    ref = api(f"{base}/git/ref/tags/{tag}", missing_ok=True)
    if ref is None:
        return False
    obj = ref["object"]
    for _ in range(5):
        if obj["type"] != "tag":
            break
        obj = api(f"{base}/git/tags/{obj['sha']}")["object"]
    if obj.get("type") != "commit" or obj.get("sha") != source:
        raise ValueError("Existing version tag points to different source; tags are never moved or deleted")
    return True


def prepare_release(plan, notes, title, *, publish_now=False):
    if not shutil.which("gh"):
        raise RuntimeError("GitHub CLI is required for uploading; authenticate with gh auth login")
    base = "repos/" + REPO
    tag = quote(plan["tag"], safe="")
    source = plan["source_commit"]
    if api(f"{base}/commits/{source}")["sha"] != source:
        raise ValueError("Build source does not resolve exactly on GitHub")
    check_tag(base, tag, source)
    release = find_release(base, plan["tag"])
    if release is not None and not release["draft"]:
        raise ValueError("This release is already public; this tool does not modify published releases")
    if release is None:
        gh("release", "create", plan["tag"], "--repo", REPO, "--target", source,
           "--title", title, "--notes-file", str(notes), "--draft", "--prerelease")
        release = find_release(base, plan["tag"])
    if release is None:
        raise RuntimeError("The draft did not appear in the authenticated release list")
    release_path = f"{base}/releases/{int(release['id'])}"
    if release["tag_name"] != plan["tag"] or not release["draft"]:
        raise ValueError("Expected a private draft for this version")
    if not check_tag(base, tag, source):
        target = quote(release["target_commitish"], safe="")
        if api(f"{base}/commits/{target}")["sha"] != source:
            raise ValueError("Draft release targets different source")
    package = Path(plan["package"])
    checksum = package.with_suffix(package.suffix + ".sha256")
    checksum.write_text(f"{plan['sha256']}  {package.name}\n", encoding="utf-8")
    for path, label in [(package, "Windows x64 - " + plan["tag"]), (checksum, "SHA-256 checksum")]:
        release = api(release_path)
        assets = [asset for asset in release["assets"] if asset["name"] == path.name]
        if len(assets) > 1:
            raise ValueError("Duplicate release asset names")
        expected = hashlib.sha256(path.read_bytes()).digest()
        if not assets:
            gh("release", "upload", plan["tag"], str(path) + "#" + label, "--repo", REPO)
            assets = [asset for asset in api(release_path)["assets"] if asset["name"] == path.name]
        if len(assets) != 1:
            raise RuntimeError("The release asset did not appear after upload")
        downloaded = api(f"{base}/releases/assets/{int(assets[0]['id'])}", binary=True)
        if hashlib.sha256(downloaded).digest() != expected:
            raise ValueError("Existing/uploaded release asset differs from the reviewed file; no overwrite or publication")
        print("Downloaded and verified:", path.name)
    if publish_now:
        # This branch is reached only through the explicit --publish command.
        gh("release", "edit", plan["tag"], "--repo", REPO, "--draft=false", "--prerelease")
        if api(release_path)["draft"]:
            raise RuntimeError("GitHub still reports a draft; publication is not confirmed")
    print("Published prerelease:" if publish_now else "Private draft prepared:", api(release_path)["html_url"])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", type=Path, required=True)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--notes", type=Path)
    parser.add_argument("--title")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--prepare-draft", action="store_true", help="Explicitly upload this release to a private draft only")
    mode.add_argument("--publish", action="store_true", help="Explicitly prepare, verify and publish this one prerelease")
    args = parser.parse_args(argv)
    notes = args.notes or ROOT / "releases" / (args.tag + ".md")
    if not notes.is_file() or not notes.read_text(encoding="utf-8").strip():
        raise ValueError("Provide a non-empty release notes file")
    plan = validate_package(args.package, args.tag)
    plan.update(repository=URL, notes=str(notes.resolve()), mode=("PUBLISH THIS PRERELEASE" if args.publish else
                "UPLOAD THIS PRIVATE DRAFT" if args.prepare_draft else "PREVIEW — no network requests or uploads"))
    print(json.dumps(plan, indent=2))
    if args.prepare_draft or args.publish:
        prepare_release(plan, notes, args.title or f"GoneQuackers {args.tag} — Windows Test Release", publish_now=args.publish)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, KeyError, zipfile.BadZipFile) as error:
        raise SystemExit(f"Release stopped: {error}")
