#!/usr/bin/env python3
"""Run the Windows virtual-controller menu regression in an explicitly marked QA folder.

The application drives real SDL/RmlUi events, starts an embedded game process,
returns via its UI, and exits. Config JSON is restored and pak bytes must not change.
This tool never imports or copies a ROM or a player save.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--launcher", help="Optional executable wrapper, such as a Wine launcher")
    parser.add_argument("--timeout", type=int, default=150)
    args = parser.parse_args()
    folder = args.folder.resolve()
    if not (folder / "portable.txt").is_file() or (folder / "qa-only.txt").read_text().strip() != "GQ_CONTROLLER_MENU_TEST":
        raise ValueError("Use an explicitly marked disposable portable QA folder")
    graphics = json.loads((folder / "graphics.json").read_text())
    if graphics.get("ar_option") != "Original" or graphics.get("res_option") != "Original":
        raise ValueError("The regression starts from Original aspect and resolution in this QA folder")
    configs = {p: p.read_bytes() for p in folder.glob("*.json")}
    pak = folder / "saves/controllerpak_1.mpk"
    before = pak.read_bytes() if pak.exists() else None
    reports = folder.parent / "reports"
    reports.mkdir(exist_ok=True)
    command = ([args.launcher] if args.launcher else []) + [str(folder / "GoinQuackersRecompiled.exe"), "--controller-menu-check", "--window", "1180x812"]
    began = time.time()
    try:
        with (reports / "menu-process.log").open("w") as output:
            run = subprocess.run(command, cwd=folder, stdout=output, stderr=subprocess.STDOUT, timeout=args.timeout)
        host_path = folder / "logs/GoinQuackers-launcher.log"
        worker_path = folder / "logs/GoinQuackers-session.log"
        if host_path.stat().st_mtime < began or worker_path.stat().st_mtime < began:
            raise RuntimeError("The test did not produce fresh role logs")
        host, worker = host_path.read_text(), worker_path.read_text()
        (reports / "menu-launcher.log").write_text(host)
        (reports / "menu-worker.log").write_text(worker)
        if run.returncode != 0 or "MENU_CHECK_PASS" not in host or "MENU_CHECK_FAIL" in host + worker:
            raise RuntimeError(f"Controller menu regression failed, exit {run.returncode}; inspect reports")
        if "Session ended: exit=0 returned=1" not in host or "Session return requested: game menu" not in worker:
            raise RuntimeError("The menu did not complete a clean retained-launcher return")
        after = pak.read_bytes() if pak.exists() else None
        if before != after:
            raise RuntimeError("The menu regression changed the QA pak")
        report = {"passed": True, "launcher_cases": host.count("MENU_CHECK_CASE"), "worker_cases": worker.count("MENU_CHECK_CASE"),
                  "pak_unchanged": True, "pak_sha256": hashlib.sha256(before).hexdigest() if before else None,
                  "exe_sha256": hashlib.sha256((folder / "GoinQuackersRecompiled.exe").read_bytes()).hexdigest(),
                  "controller": "SDL virtual gamepad", "physical_hardware_tested": False}
        (reports / "controller-menu.json").write_text(json.dumps(report, indent=2) + "\n")
        print(json.dumps(report, indent=2))
    finally:
        for path, data in configs.items():
            path.write_bytes(data)


if __name__ == "__main__":
    main()
