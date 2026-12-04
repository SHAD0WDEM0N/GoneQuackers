"""Fetch the exact upstream dependencies, including on API-imported source checkouts.

Never resets a checkout or removes local edits. Runtime patches intentionally dirty
these checkouts; only their HEAD commit is checked here.
"""
import argparse
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def run(*args, cwd=ROOT):
    subprocess.run(args, cwd=cwd, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--jobs", type=int, default=3)
    args = parser.parse_args()
    lock = json.loads((ROOT / "dependencies.lock.json").read_text())
    for dep in lock["dependencies"]:
        path = ROOT / dep["path"]
        if not (path / ".git").exists():
            if path.exists() and any(path.iterdir()):
                raise SystemExit(f"Refusing nonempty directory without Git metadata: {path}")
            path.parent.mkdir(parents=True, exist_ok=True)
            run("git", "-c", "core.longpaths=true", "clone", "--no-checkout", "--depth", "1", dep["url"], str(path))
            run("git", "fetch", "--depth", "1", "origin", dep["commit"], cwd=path)
            run("git", "-c", "core.longpaths=true", "checkout", "--detach", dep["commit"], cwd=path)
        head = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=path, text=True).strip()
        if head != dep["commit"]:
            raise SystemExit(f"{path}: expected {dep['commit']}, found {head}; preserve edits and use a fresh checkout")
        run("git", "-c", "core.longpaths=true", "submodule", "update", "--init", "--recursive", "--jobs", str(args.jobs), cwd=path)
    print("Pinned dependencies ready. Runtime patches are applied during configure.")


if __name__ == "__main__":
    main()
