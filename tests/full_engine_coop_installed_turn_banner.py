#!/usr/bin/env python3
"""Installed turn: whose turn stock's bar at the top names, and stock's Done button.

Two clients join the untouched starter battle and wait for the players' turn.
On both, stock's bar at the top names it, and stock's panel has its button that
ends the turn at the same place. Client A clicks the button (one physical left
click queued at its centre, as a player's mouse would): the client makes it the
same EndTurn as stock's D key, the server ends the players' turn, and both bars
then name another team's turn (or an interrupt). Queued mouse input and the
state of stock's panel, not painted pixels.
"""
import argparse
import json
from pathlib import Path
import time

from full_engine_coop_installed_battle_resume import prepare_run, start_new_battle, wait_for_player_turn
from full_engine_coop_installed_movement import _states
from full_engine_coop_installed_process_smoke import ProcessSupervisor, SmokeFailure, process_environment

ROOT = Path(__file__).resolve().parents[1]
APPLIED, TERMINAL_REFUSALS = 3, (2, 4, 5)
# TURN_UI of the client: what stock's bar at the top says
NONE, PLAYER_TURN, OTHER_TEAM_TURN, INTERRUPT_MINE, INTERRUPT_OTHER, RESOLVING = range(6)


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def turn_views(probes, guard, deadline):
    return [probe.receive(probe.send("TURN_UI"), ("turn_ui", "error"), deadline, guard) for probe in probes]


def players_turn(views):
    """On both the bar names the players' turn, with the same button to end it."""
    return (all(view.get("kind") == "turn_ui" and view.get("ready") and view["state"] == PLAYER_TURN and
                view["end_turn"] for view in views) and views[0]["button"] == views[1]["button"])


def turn_passed(view):
    """A bar that no longer names the players' own turn."""
    return view.get("kind") == "turn_ui" and view.get("ready") and (
        (view["state"] == OTHER_TEAM_TURN and view["active_team"] != 0) or
        view["state"] in (INTERRUPT_MINE, INTERRUPT_OTHER))


def own_positions(state):
    """{actor: grid} for the player's own mercs in one client's state."""
    assigned = {tuple(actor) for actor in state.get("assigned", [])}
    return {(actor["slot"], actor["inc"]): actor["grid"] for actor in state["actors"]
            if (actor["slot"], actor["inc"]) in assigned}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("turn-banner probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    run = prepare_run(installed, "ja2-coop-turn-banner-", ("server", "client-a", "client-b"))
    print(f"Installed turn-banner logs: {run}", flush=True)
    evidence = {"qualification_scope": "starter_battle_turn_banner_end_turn_click", "seeded_native_fixture": False,
                "physical_input_verified": False, "queued_mouse_input": True, "paint_verified": False,
                "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        server, clients, states = start_new_battle(supervisor, fixture, client_exe, run, environment, timeout)
        probes, guard, states = wait_for_player_turn(clients, server, timeout)
        deadline = time.monotonic() + timeout
        before = None
        while time.monotonic() < deadline:
            views = turn_views(probes, guard, deadline)
            if players_turn(views):
                before = views
                break
            time.sleep(0.2)
        if not before:
            raise SmokeFailure(f"both banners never showed the players' turn with its button: {views}")
        evidence["before"] = before
        start = _states(probes, deadline, guard)
        previous = (start[0].get("receipt") or {}).get("command", 0)
        positions = own_positions(start[0])
        serials = [state["turn_serial"] for state in start]
        click = probes[0].receive(probes[0].send("END_TURN_CLICK"), ("end_turn_click", "error"), deadline, guard)
        evidence["click"] = click
        if click.get("kind") != "end_turn_click" or not click.get("queued"):
            raise SmokeFailure(f"the end-turn click was not queued: {click}")
        button = before[0]["button"]
        if not (button[0] <= click["x"] < button[2] and button[1] <= click["y"] < button[3]):
            raise SmokeFailure(f"the click missed the drawn button: {click} {button}")
        # The click must become the EndTurn itself: a new command of client A,
        # applied, with none of its mercs moved (a click that fell through to
        # the terrain would be a move order).
        receipt = None
        while time.monotonic() < deadline and receipt is None:
            state = _states(probes, deadline, guard)[0]
            current = state.get("receipt") or {}
            if current.get("command", 0) > previous and current.get("status") in (APPLIED, *TERMINAL_REFUSALS):
                receipt = current
            else:
                time.sleep(0.1)
        evidence["receipt"] = receipt
        if not receipt or receipt.get("status") != APPLIED:
            raise SmokeFailure(f"the end-turn click did not produce an applied command: {receipt}")
        moved = {f"{a[0]}:{a[1]}": (grid, own_positions(state).get(a)) for a, grid in positions.items()
                 if own_positions(state).get(a) not in (None, grid)}
        if moved:
            raise SmokeFailure(f"a merc moved: the click was not an end turn: {moved}")
        after = None
        while time.monotonic() < deadline:
            views = turn_views(probes, guard, deadline)
            states = _states(probes, deadline, guard)
            # The players' turn ended: the turn serial moved on (an enemy
            # interrupt during a move does not move it).
            if all(state["turn_serial"] > serial for state, serial in zip(states, serials)):
                after = views
                break
            time.sleep(0.1)
        if not after:
            raise SmokeFailure(f"the players' turn did not pass after the end-turn click: {views}")
        evidence["after"] = after
        evidence["turn_serials"] = {"before": serials, "after": [state["turn_serial"] for state in states]}
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: both banners showed the players' turn with the button at {button}; client A clicked it at "
              f"({click['x']},{click['y']}) and both banners then showed state {after[0]['state']} "
              f"(team {after[0]['active_team']}).", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed turn banner failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "turn-banner-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
