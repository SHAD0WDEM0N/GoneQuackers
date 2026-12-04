"""Run state-checked Windows save tests in an existing, isolated portable folder.

Extract the complete Windows package, add portable.txt and a supported imported
ROM, and replace its EXE with a build containing --qa-plan. Never select a folder
containing real player progress. --launcher supplies Wine on a Linux test host.
"""
import argparse
import hashlib
import json
import shutil
import subprocess
from pathlib import Path
from check_pak import inspect

CASES = ("new-game", "reload", "second-slot", "reload-both", "load-trail", "return-sessions")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game_dir", type=Path)
    parser.add_argument("--launcher", type=Path)
    parser.add_argument("--case", choices=CASES)
    args = parser.parse_args()
    game = args.game_dir.resolve()
    if not (game / "portable.txt").is_file():
        raise ValueError("QA requires portable.txt in an isolated folder")
    exe = game / "GoinQuackersRecompiled.exe"
    pak = game / "saves/controllerpak_1.mpk"
    reports = game.parent / "reports"
    reports.mkdir(exist_ok=True)
    for case in ([args.case] if args.case else CASES):
        if case == "new-game" and pak.exists():
            raise ValueError("New-game test requires a fresh folder without an existing pak")
        plan_name = case + ".plan"
        if case == "return-sessions":
            flags = ["--launcher-menu", "--session-smoke", "--graphics-api", "Vulkan"]
        else:
            shutil.copy2(Path(__file__).parent / plan_name, game / plan_name)
            flags = ["--boot", "--graphics-api", "Vulkan", "--qa-plan", plan_name]
        command = ([str(args.launcher.resolve())] if args.launcher else []) + [str(exe), *flags]
        with (reports / (case + "-process.log")).open("wb") as output:
            completed = subprocess.run(command, cwd=game, stdout=output, stderr=subprocess.STDOUT, timeout=300)
        log_name = "GoinQuackers-launcher.log" if case == "return-sessions" else "GoinQuackers-session.log"
        log = game / "logs" / log_name
        if not log.is_file(): log = game / log_name  # Older diagnostic packages.
        shutil.copy2(log, reports / (case + "-session.log"))
        text = log.read_text(errors="replace")
        marker = "SESSION_SMOKE_PASS cycles=2" if case == "return-sessions" else "QA_PASS "
        if completed.returncode or marker not in text or "QA_FAIL " in text or "SESSION_SMOKE_FAIL" in text or "Crash:" in text:
            raise RuntimeError(f"{case} failed, exit={completed.returncode}; inspect {reports}")
        report = inspect(pak)
        expected = 1 if case in ("new-game", "reload") else 2
        if len(report["notes"]) != expected:
            raise ValueError(f"{case}: expected {expected} notes, got {len(report['notes'])}")
        baseline = reports / ({"reload": "new-game", "second-slot": "new-game", "reload-both": "second-slot", "return-sessions": "load-trail"}.get(case, "") + "-pak.json")
        if case in ("reload", "reload-both", "return-sessions"):
            if report["sha256"] != json.loads(baseline.read_text())["sha256"]:
                raise ValueError(f"{case}: read-only restart changed the pak")
            report["pak_unchanged"] = True
        if case == "second-slot":
            after = {n["name"]: n["payload_sha256"] for n in report["notes"]}
            for note in json.loads(baseline.read_text())["notes"]:
                if after.get(note["name"]) != note["payload_sha256"]:
                    raise ValueError("Saving the second slot changed the existing note")
            report["previous_note_payloads_preserved"] = True
        report["case"] = case
        report["exe_sha256"] = hashlib.sha256(exe.read_bytes()).hexdigest()
        shutil.copy2(pak, reports / (case + ".mpk"))
        (reports / (case + "-pak.json")).write_text(json.dumps(report, indent=2) + "\n")
        print(f"PASS {case}: {len(report['notes'])} notes, valid pak, clean process exit", flush=True)


if __name__ == "__main__":
    main()
