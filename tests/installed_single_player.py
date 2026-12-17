#!/usr/bin/env python3
"""Play the ordinary single-player game without a window on an installed JA2: a new game from
the main menu, four hired mercs, the landing in Omerta, its battle with a quick save and a
quick load in the middle, and the victory. Takes about three minutes; the installation is only read."""
import argparse
import re
import tempfile
import time
from pathlib import Path

from full_engine_coop_installed_process_smoke import (
    ProcessSupervisor, SmokeFailure, fingerprint_installed_inputs, installed_content_roots, make_run_root,
    process_environment, require_absolute_existing_paths, selected_configuration)

LINE = re.compile(r"^\[single player\] +\d+ s  (.*)$", re.MULTILINE)


def check(log: str) -> dict:
    """What happened, or SmokeFailure when a step of the game is missing."""
    said = LINE.findall(log)
    steps = {}
    for name, pattern in (("hired", r"hired (\d+)"), ("landed", r"landed: mercs (\d+) enemies (\d+)"),
                          ("saved", r"quick save"), ("loaded", r"loaded: (.*)"),
                          ("won", r"won: turns (\d+) shots (\d+) mercs (\d+)")):
        found = next((match for match in (re.fullmatch(pattern, line) for line in said) if match), None)
        if found is None:
            raise SmokeFailure(f"the game never got to \"{name}\"; it said last: {said[-3:]}")
        steps[name] = found.groups()
    if steps["hired"] != ("4",):
        raise SmokeFailure(f"hired {steps['hired'][0]} mercs of 4")
    if steps["loaded"] != ("as it was saved",):
        raise SmokeFailure("the quick load did not bring the quick save back")
    return steps


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--installed-data-root", type=Path, required=True)
    parser.add_argument("--timeout-seconds", type=int, default=900)
    arguments = parser.parse_args()
    executable, installed = require_absolute_existing_paths(arguments.executable, arguments.installed_data_root)
    settings, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    before = fingerprint_installed_inputs([settings, configuration], roots)
    run = Path(tempfile.mkdtemp(prefix="ja2-single-player-")) / "game"
    make_run_root(run, settings, configuration, roots)
    for name in ("Profiles/UserProfile_JA2113", "home"):
        (run / name).mkdir(parents=True)
    print(f"Single-player log: {run}", flush=True)
    supervisor = ProcessSupervisor()
    try:
        game = supervisor.start("game", [str(executable)], run, {**process_environment(), "HOME": str(run / "home")})
        until = time.monotonic() + arguments.timeout_seconds
        while game.process.poll() is None and time.monotonic() < until:
            time.sleep(0.5)
        ended = game.process.poll()
    finally:
        supervisor.cleanup()
    try:
        steps = check(game.log_path.read_text(encoding="utf-8", errors="replace"))
        if ended != 0:
            raise SmokeFailure("the game did not stop" if ended is None else f"the game ended with {ended}")
        if fingerprint_installed_inputs([settings, configuration], roots) != before:
            raise SmokeFailure("the installation was changed")
    except SmokeFailure as error:
        print(f"Single-player game failed: {error}")
        return 1
    print(f"Single-player game passed: {steps}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
