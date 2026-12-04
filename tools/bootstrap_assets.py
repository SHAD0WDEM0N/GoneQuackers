"""Fetch unchanged launcher fonts from the pinned source, verifying every SHA-256.

The source-only GitLab import excludes these large binary files. These are
launcher fonts, never game assets or ROM data. Existing files are only accepted
when they match the lock file.
"""
import hashlib
import json
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    lock = json.loads((ROOT / "dependencies.lock.json").read_text())
    commit = lock["upstream"]["commit"]
    for asset in lock["launcher_fonts"]:
        path = ROOT / asset["path"]
        if path.exists():
            data = path.read_bytes()
        else:
            url = asset.get("url", f"https://raw.githubusercontent.com/n64hub/donald-duck-goin-quackers-recomp/{commit}/{asset['path']}")
            with urllib.request.urlopen(url, timeout=120) as response:
                data = response.read(8 * 1024 * 1024 + 1)
        if len(data) != asset["size"] or hashlib.sha256(data).hexdigest() != asset["sha256"]:
            raise SystemExit(f"Launcher font verification failed: {path}")
        if not path.exists():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        print(f"Verified {asset['path']}")


if __name__ == "__main__":
    main()
