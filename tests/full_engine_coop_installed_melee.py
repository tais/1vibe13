#!/usr/bin/env python3
"""Installed melee: a punch (empty hand) or a knife stab at an enemy.

Two clients join the untouched starter battle and wait for the player's turn.
The test host empties one merc's hand (or gives it a knife from the game
data), puts it on a free tile next to the nearest enemy (or, with --walk-up,
two or three tiles from an enemy it sees), facing it, and lets it look (a
seeded placement).

Adjacent: the merc's owner presses F (the Screen picks melee targeting from
the hand item) and Enter on that enemy through the shipping controller.

Walk-up: stock's mouse. The owner selects the merc on its TEAM face, points
at the enemy (the stock melee cursor shows), clicks to lock it and clicks to
strike. The server gives the merc stock's pending strike and walks it to
stock's action tile; orders wait meanwhile; on arrival stock's own pending
action starts the strike, which the attack tracker then follows. A walk an
enemy interrupt halts ends as interrupted, and the owner clicks again.

Either way the server runs the stock HandleItem stab or punch, the attack
tracker sees the strike resolve, and both clients show the merc's action
points spent. A hit is a dice roll, so damage is recorded, not required.
Queued key and mouse input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import time

from full_engine_coop_installed_battle_resume import prepare_run, start_new_battle, wait_for_player_turn
from full_engine_coop_installed_cursor import KNIFE, PUNCH, click, mouse_at, wait_cursor, wait_selected
from full_engine_coop_installed_hover import actor_screen, centre
from full_engine_coop_installed_movement import _actor, _states
from full_engine_coop_installed_process_smoke import (
    ProcessSupervisor, SmokeFailure, log_text, process_environment, wait_for_marker,
)

ROOT = Path(__file__).resolve().parents[1]
PLACED = re.compile(r"\[co-op entry test\] melee placed: actor=(\d+):(\d+); target=(\d+):(\d+); grid=(-?\d+); "
                    r"target-grid=(-?\d+); hand=(\d+); action-grid=(-?\d+); sees=(\d)(?:; cost=(-?\d+); ap=(-?\d+))?")
WALK_ENDED = re.compile(r"\[dedicated\] melee walk-up ended \(([a-z ]+)\)")
APPLIED, TERMINAL_REFUSALS = 3, (2, 4, 5)
CANCELLED, NATIVE_ATTACK_INTERRUPTED = 5, 21
WALK_UP_ATTEMPTS = 3


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--mode", choices=("fist", "knife"), default="fist")
    parser.add_argument("--walk-up", action="store_true",
                        help="place the merc two or three tiles away and strike with stock's mouse")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def placement(text, merc):
    """The host's placement report for this merc, or None."""
    for match in PLACED.finditer(text):
        # The adjacent placement prints no cost or AP.
        values = [None if value is None else int(value) for value in match.groups()]
        if tuple(values[:2]) == tuple(merc):
            return {"target": (values[2], values[3]), "grid": values[4], "target_grid": values[5],
                    "hand": values[6], "action_grid": values[7], "sees": bool(values[8]),
                    "cost": values[9], "ap": values[10]}
    return None


def walk_endings(text):
    """Why the server ended each walk-up short, in order."""
    return WALK_ENDED.findall(text)


def strike_by_mouse(probe, guard, deadline, merc, target, target_grid, knife):
    """Stock's mouse: the merc chosen on its TEAM face, the mouse on the enemy
    (stock's melee cursor), a click to lock it in turn-based play and a click to
    strike."""
    portrait = probe.receive(probe.send("PORTRAIT_POINT", *merc), ("portrait_point", "error"), deadline, guard)
    if portrait.get("kind") != "portrait_point" or not portrait.get("found"):
        raise SmokeFailure(f"the TEAM panel does not show merc {merc}'s face: {portrait}")
    click(probe, guard, deadline, *portrait["point"], "LEFT")
    wait_selected(probe, guard, deadline, lambda selected: selected == tuple(merc))
    centred = probe.receive(probe.send("CENTER", target_grid), ("center", "error"), deadline, guard)
    if centred.get("kind") != "center" or not centred.get("centred"):
        raise SmokeFailure(f"client A could not look at the enemy: {centred}")
    point, until = None, min(deadline, time.monotonic() + 10)
    while point is None and time.monotonic() < until:
        drawn = actor_screen(probe, guard, deadline, target)
        if drawn:
            point = centre(drawn["box"])
        else:
            time.sleep(0.1)
    if point is None:
        raise SmokeFailure(f"client A does not draw enemy {target}")
    mouse_at(probe, guard, deadline, *point)
    cursor = wait_cursor(probe, guard, deadline, KNIFE if knife else PUNCH)
    click(probe, guard, deadline, *point, "LEFT")
    click(probe, guard, deadline, *point, "LEFT")
    return {"point": list(point), "cursor": cursor}


def last_command(state):
    """The command of the newest receipt a client holds (0 before any)."""
    return (state.get("receipt") or {}).get("command") or 0


def await_walk_up(probes, guard, deadline, owner, merc, start, before_ap, previous):
    """Follows one walk-up strike to its receipt: the command both clients'
    orders waited for, the tiles they showed the merc on and the outcome.
    `previous` is the owner's newest receipt before the clicks; a refusal can
    come and go between two looks, so a newer receipt names the command too."""
    command, blocked, tiles = 0, [False, False], [[start], [start]]
    while time.monotonic() < deadline:
        states = _states(probes, deadline, guard)
        command = command or states[owner].get("outstanding") or 0
        if not command and last_command(states[owner]) > previous:
            command = last_command(states[owner])
        for index, state in enumerate(states):
            blocked[index] = blocked[index] or bool(command and state["commands_blocked"])
            grid = _actor(state, merc)["grid"]
            if grid != tiles[index][-1]:
                tiles[index].append(grid)
        receipt = states[owner].get("receipt") or {}
        if command and receipt.get("command") == command and receipt.get("status") in (APPLIED, *TERMINAL_REFUSALS):
            ap = shared(states, merc, "ap")
            settled = shared(states, merc, "grid") is not None and not any(state["commands_blocked"] for state in states)
            if receipt["status"] != APPLIED or (settled and ap is not None and ap < before_ap):
                return {"command": command, "receipt": receipt, "blocked": blocked, "tiles": tiles, "ap": ap,
                        "grid": shared(states, merc, "grid")}
        time.sleep(0.1)
    raise SmokeFailure("the walk-up strike never finished on both clients")


def shared(states, identity, field):
    """The value both clients show for the actor's field, or None while they differ."""
    values = {_actor(state, identity)[field] for state in states}
    return values.pop() if len(values) == 1 else None


def target_life(states, identity):
    """The enemy's life both clients show; "gone" once a killing blow removed it
    from a replica's rendered actors (a stab can kill)."""
    lives = set()
    for state in states:
        matches = [actor for actor in state.get("actors", []) if (actor["slot"], actor["inc"]) == tuple(identity)]
        lives.add(matches[0]["life"] if len(matches) == 1 and matches[0].get("pose") else "gone")
    return lives.pop() if len(lives) == 1 else None


def adjacent(columns, first, second):
    """Whether two tiles touch (the eight neighbours) on a map this wide."""
    rows, cols = first // columns - second // columns, first % columns - second % columns
    return max(abs(rows), abs(cols)) == 1


def walk_up(args, evidence, supervisor, server, clients, probes, guard, deadline, owner, merc, placed,
            before_ap, before_life):
    """Stock's mouse strikes the enemy two or three tiles away; an attempt an
    enemy interrupt or a sighting halts is clicked again at the next chance."""
    attempts, outcome = [], None
    start, start_ap = placed["grid"], before_ap
    for _ in range(WALK_UP_ATTEMPTS):
        states = _states(probes, deadline, guard)
        previous = last_command(states[owner])
        # An enemy interrupt may have moved the target since the placement.
        target_grid = shared(states, tuple(placed["target"]), "grid")
        if target_grid is None:
            raise SmokeFailure("the clients disagree on the enemy's tile before the strike")
        pointer = strike_by_mouse(probes[owner], guard, deadline, merc, placed["target"], target_grid,
                                  args.mode == "knife")
        result = dict(await_walk_up(probes, guard, deadline, owner, merc, start, start_ap, previous), **pointer,
                      start=start, start_ap=start_ap, target_grid=target_grid)
        attempts.append(result)
        evidence["attempts"] = attempts
        status, reason = result["receipt"]["status"], result["receipt"]["reason"]
        if status == APPLIED:
            outcome = result
            break
        if (status, reason) != (CANCELLED, NATIVE_ATTACK_INTERRUPTED):
            raise SmokeFailure(f"the {args.mode} walk-up was refused: {result['receipt']}")
        # Halted short (stock): at the player's next chance the owner clicks again.
        probes, guard, states = wait_for_player_turn(clients, server, args.timeout_seconds)
        while any(state["commands_blocked"] for state in states) and time.monotonic() < deadline:
            time.sleep(0.2)
            probes, guard, states = wait_for_player_turn(clients, server, args.timeout_seconds)
        start, start_ap = shared(states, merc, "grid"), shared(states, merc, "ap")
    evidence["walk_endings"] = walk_endings(log_text(server))
    if outcome is None:
        raise SmokeFailure(f"every {args.mode} walk-up was halted before the strike")
    states = _states(probes, deadline, guard)
    columns = states[owner]["columns"]
    tiles = outcome["tiles"]
    if (not all(outcome["blocked"]) or any(len(path) < 2 or path[0] != outcome["start"] for path in tiles) or
            outcome["grid"] is None or not adjacent(columns, outcome["grid"], outcome["target_grid"]) or
            (outcome is attempts[0] and outcome["grid"] != placed["action_grid"])):
        raise SmokeFailure(f"the strike did not follow stock's walk-up on both clients: {outcome}")
    spent = outcome["start_ap"] - outcome["ap"]
    evidence["after"] = {"ap": outcome["ap"], "spent": spent, "target_life": target_life(states, placed["target"]),
                         "cursor_cost": placed["cost"] if outcome is attempts[0] else None}
    for client in clients:
        supervisor.stop(client, expected_exit=0, timeout_seconds=30)
    evidence["passed"] = True
    print(f"PASS: merc {merc[0]}:{merc[1]} walked {' -> '.join(map(str, tiles[0]))} and struck enemy "
          f"{placed['target'][0]}:{placed['target'][1]} with {'a fist' if args.mode == 'fist' else 'a knife'} "
          f"({len(attempts)} click{'s' if len(attempts) > 1 else ''}); orders waited on both clients; AP "
          f"{outcome['start_ap']} -> {outcome['ap']} (cursor cost {evidence['after']['cursor_cost']}); enemy life "
          f"{before_life} -> {evidence['after']['target_life']}.", flush=True)
    return 0


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("melee probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    reach = "walk_up" if args.walk_up else "adjacent"
    run = prepare_run(installed, f"ja2-coop-melee-{args.mode}{'-far' if args.walk_up else ''}-",
                      ("server", "client-a", "client-b"))
    print(f"Installed melee logs: {run}", flush=True)
    evidence = {"qualification_scope": f"starter_battle_{reach}_{args.mode}", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    began = time.monotonic()
    evidence["seconds"] = {}
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        server, clients, states = start_new_battle(supervisor, fixture, client_exe, run, environment, timeout)
        owner = 0
        merc = next((tuple(actor) for actor in states[owner]["assigned"]
                     if _actor(states[owner], tuple(actor))["life"] > 0), None)
        if not merc:
            raise SmokeFailure("the player has no living merc")
        evidence["merc"] = list(merc)
        evidence["seconds"]["battle"] = round(time.monotonic() - began, 1)
        trigger = run / "server" / "melee-trigger.request"
        trigger.write_text(f"{merc[0]} {merc[1]} {args.mode}{' far' if args.walk_up else ''}\n", encoding="ascii")
        trigger.rename(run / "server" / "melee-trigger.txt")
        wait_for_marker(server, "[co-op entry test] melee pla", timeout)
        placed = placement(log_text(server), merc)
        evidence["placement"] = placed
        evidence["seconds"]["placed"] = round(time.monotonic() - began, 1)
        if not placed:
            raise SmokeFailure("the host could not place the merc for the strike")
        if not placed["sees"] or (placed["action_grid"] != placed["grid"]) != args.walk_up:
            raise SmokeFailure(f"the placement is not a stock {reach} melee position: {placed}")
        if (args.mode == "fist") != (placed["hand"] == 0):
            raise SmokeFailure(f"the hand is not set up for {args.mode}: {placed}")
        probes, guard, states = wait_for_player_turn(clients, server, timeout)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline and shared(states, merc, "grid") != placed["grid"]:
            time.sleep(0.2)
            probes, guard, states = wait_for_player_turn(clients, server, timeout)
        before_ap = shared(states, merc, "ap")
        before_life = target_life(states, placed["target"])
        evidence["before"] = {"ap": before_ap, "target_life": before_life}
        if before_ap is None:
            raise SmokeFailure("the clients disagree on the merc before the strike")
        if args.walk_up:
            return walk_up(args, evidence, supervisor, server, clients, probes, guard, deadline, owner, merc,
                           placed, before_ap, before_life)
        reply = probes[owner].receive(probes[owner].send("MELEE", *merc, *placed["target"]), ("melee", "error"),
                                      deadline, guard)
        evidence["reply"] = reply
        if reply.get("kind") != "melee" or not reply.get("melee_hand") or not reply.get("submitted"):
            raise SmokeFailure(f"the controller did not submit the {args.mode} attack: {reply}")
        outcome = None
        while time.monotonic() < deadline:
            states = [probe_state for probe_state in
                      wait_for_player_turn(clients, server, timeout)[2]]
            receipt = states[owner].get("receipt") or {}
            if receipt.get("command") == reply["command"] and receipt.get("status") in TERMINAL_REFUSALS:
                raise SmokeFailure(f"the {args.mode} attack was refused: {receipt}")
            if receipt.get("command") == reply["command"] and receipt.get("status") == APPLIED:
                ap = shared(states, merc, "ap")
                if ap is not None and ap < before_ap:
                    outcome = {"ap": ap, "target_life": target_life(states, placed["target"]), "receipt": receipt}
                    break
            time.sleep(0.2)
        if outcome is None:
            raise SmokeFailure(f"both clients never showed the {args.mode} attack's points spent")
        evidence["after"] = outcome
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: merc {merc[0]}:{merc[1]} struck enemy {placed['target'][0]}:{placed['target'][1]} with "
              f"{'a fist' if args.mode == 'fist' else 'a knife'}; AP {before_ap} -> {outcome['ap']} on both clients; "
              f"enemy life {before_life} -> {outcome['target_life']}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed melee failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "melee-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
