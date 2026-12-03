"""Compare actual launcher first-frame milestones in a fresh portable test folder.

No ROM or player save is needed. The app's startup smoke mode closes normally
three seconds after its first UI update. The full-quality comparison restores
the old dummy N64 drawing path without changing saved graphics preferences.
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game_dir", type=Path)
    parser.add_argument("--launcher", type=Path)
    parser.add_argument("--runs", type=int, default=2)
    args = parser.parse_args()
    game = args.game_dir.resolve()
    if not (game / "portable.txt").is_file() or (game / "saves/controllerpak_1.mpk").exists():
        raise ValueError("Use a fresh portable test folder without player saves")
    if not 1 <= args.runs <= 10:
        raise ValueError("--runs must be between 1 and 10")
    reports = game.parent / "startup-reports"
    reports.mkdir(exist_ok=True)
    results = []
    command = ([str(args.launcher.resolve())] if args.launcher else []) + [
        str(game / "GoinQuackersRecompiled.exe"), "--launcher-menu", "--window", "1280x720", "--startup-smoke"]
    for _ in range(args.runs):
        for mode in ("previous-quality", "lightweight"):
            env = os.environ.copy()
            env.pop("GQ_LAUNCHER_FULL_QUALITY", None)
            if mode == "previous-quality":
                env["GQ_LAUNCHER_FULL_QUALITY"] = "1"
            number = len(results)
            began = time.monotonic()
            with (reports / f"process-{number}.log").open("wb") as output:
                completed = subprocess.run(command, cwd=game, env=env, stdout=output,
                                           stderr=subprocess.STDOUT, timeout=120)
            log = game / "logs/GoinQuackers-launcher.log"
            text = log.read_text(errors="replace")
            (reports / f"startup-{number}.log").write_text(text)
            first_frame = re.search(r"Startup: ([0-9.]+) ms launcher first frame", text)
            result = {"mode": mode, "exit": completed.returncode,
                      "process_wall_seconds": time.monotonic() - began,
                      "first_ui_update_ms": float(first_frame[1]) if first_frame else None,
                      "milestones": [line for line in text.splitlines() if "Startup:" in line]}
            results.append(result)
            (reports / "startup-comparison.json").write_text(json.dumps(results, indent=2) + "\n")
            print(json.dumps(result), flush=True)
            if completed.returncode or not first_frame or "STARTUP_SMOKE_PASS" not in text or "Crash:" in text:
                raise RuntimeError(f"{mode} failed; inspect {reports}")


if __name__ == "__main__":
    main()
