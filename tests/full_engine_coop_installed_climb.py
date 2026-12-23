#!/usr/bin/env python3
"""Installed climbing: J onto a roof, a walk and a look around there, and back down.

Two clients win the starter battle (seeded) and A9 stays loaded for peaceful
play. The test host moves one of a player's mercs to the nearest tile below a
climbable roof (a seeded placement). Before that, a click on the head of another
of the player's mercs selects that merc and moves nobody. The player presses J (the controller's
traverse; J on the Screen): the server runs the stock J choice, the merc
climbs, and both clients show it on the roof. The view of the merc's player goes
up along (stock's ChangeInterfaceLevel): a click on a roof tile walks the merc
there, and one beside the roof gives stock's "Path Blocked". Tab shows the
ground, where a click on a tile gives that line too and moves nobody, and Tab
again the roofs. J again climbs back down, the view goes along, and both clients
show the merc on the ground. A click at the merc's feet means the merc's tile, on
the ground and on the roof. Controller input, not physical OS input; the pictures
are kept.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_bayonet import messages, refusal_lines
from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_hover import actor_screen, inside
from full_engine_coop_installed_movement import _Probe, _states, _actor
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
SITE = re.compile(r"\[co-op entry test\] climb site: actor=(\d+):(\d+); grid=(-?\d+)")
APPLIED, TERMINAL_REFUSALS = 3, (2, 4, 5)
PATH_BLOCKED = "Path Blocked"  # TacticalStr[NO_PATH]
NO_PATH_REASON = 25  # CoopTacticalIntentReceiptReason::NoPath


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


def climb_site(text, merc):
    """The grid the host reported for this merc, or None."""
    for match in SITE.finditer(text):
        if (int(match.group(1)), int(match.group(2))) == tuple(merc):
            return int(match.group(3))
    return None


def shared_place(states, identity):
    """(grid, level) both clients show for the merc, or None while they differ."""
    places = {(_actor(state, identity)["grid"], _actor(state, identity)["level"]) for state in states}
    return places.pop() if len(places) == 1 else None


def wait_place(probes, guard, identity, predicate, deadline, what):
    last = None
    while time.monotonic() < deadline:
        last = shared_place(_states(probes, deadline, guard), identity)
        if last is not None and predicate(last):
            return last
        time.sleep(0.2)
    raise SmokeFailure(f"both clients never showed the merc {what}: last={last}")


def view_level(probe, guard, deadline):
    reply = probe.receive(probe.send("CAMERA"), ("camera", "error"), deadline, guard)
    if reply.get("kind") != "camera" or not reply.get("ready"):
        raise SmokeFailure(f"the client shows no tactical view: {reply}")
    return reply["level"]


def wait_view(probe, guard, level, deadline, what):
    until = min(deadline, time.monotonic() + 15)
    while view_level(probe, guard, deadline) != level:
        if time.monotonic() > until:
            raise SmokeFailure(f"the view never showed level {level} {what}")
        time.sleep(0.1)


def press(probe, guard, key, deadline):
    reply = probe.receive(probe.send("TACTICAL_KEY", key), ("tactical_key", "error"), deadline, guard)
    if not reply.get("queued"):
        raise SmokeFailure(f"{key} was not queued: {reply}")


def picture(probe, guard, deadline):
    reply = probe.receive(probe.send("SCREENSHOT"), ("screenshot", "error"), deadline, guard)
    if reply.get("kind") != "screenshot":
        raise SmokeFailure(f"no picture: {reply}")
    time.sleep(0.5)


def feet_mean_own_tile(probe, guard, identity, grid, deadline):
    shown = actor_screen(probe, guard, deadline, identity)
    if not shown or shown["tile"] != grid:
        raise SmokeFailure(f"a click at the merc's feet on {grid} means another tile: {shown}")


def grid_point(probe, guard, grid, deadline):
    reply = probe.receive(probe.send("GRID_POINT", grid), ("grid_point", "error"), deadline, guard)
    return reply["point"] if reply.get("found") else None


def head_point(box):
    """A point on the head: high on the body, where the tile behind it is what lies under the mouse."""
    return (box[0] + box[2]) // 2, box[1] + max(2, (box[3] - box[1]) // 8)


def clickable_by_the_head(boxes):
    """The mercs whose head no body in front of them covers; in front is lower on the screen, as in the client."""
    return [identity for identity, box in boxes.items()
            if not any(inside(head_point(box), other) and other[3] > box[3]
                       for key, other in boxes.items() if key != identity)]


def selected(probe, guard, deadline):
    actor = probe.receive(probe.send("INVENTORY_UI"), ("inventory_ui", "error"), deadline, guard).get("actor")
    return tuple(actor) if actor else None


def select_by_the_head(probes, guard, owner, own, deadline, evidence):
    """A click on the head of one of the player's own mercs selects that merc."""
    probe = probes[owner]
    boxes = {}
    for identity in own:
        shown = actor_screen(probe, guard, deadline, identity)
        if shown:
            boxes[identity] = shown["box"]
    before = selected(probe, guard, deadline)
    for identity in clickable_by_the_head(boxes):
        if identity == before:
            continue
        point = head_point(boxes[identity])
        places = {actor: shared_place(_states(probes, deadline, guard), actor) for actor in own}
        click(probe, guard, deadline, *point, "LEFT")
        until = min(deadline, time.monotonic() + 5)
        while selected(probe, guard, deadline) != identity:
            if time.monotonic() > until:
                raise SmokeFailure(f"a click on the head of {identity} at {point} did not select that merc")
            time.sleep(0.1)
        time.sleep(2.0)
        after = {actor: shared_place(_states(probes, deadline, guard), actor) for actor in own}
        if after != places:
            raise SmokeFailure(f"a click on the head of {identity} moved somebody: {places} -> {after}")
        evidence["selected_by_the_head"] = {"merc": identity, "point": point, "before": before}
        return
    raise SmokeFailure(f"no merc of the player to click on: {boxes}, selected {before}")


def steps_around():
    """Tiles near a merc, two away first: far enough to see the walk, and most likely still on the same roof."""
    return sorted(((row, column) for row in range(-3, 4) for column in range(-3, 4) if (row, column) != (0, 0)),
                  key=lambda step: (abs(max(abs(step[0]), abs(step[1])) - 2), step))


def walk_on_the_roof(probes, guard, owner, identity, deadline, evidence):
    """Clicks one tile after the other around the merc until the merc walks to one (the server refuses those beside
    the roof). Returns that tile."""
    states = _states(probes, deadline, guard)
    start = shared_place(states, identity)[0]
    columns = states[owner]["columns"]
    for row, column in steps_around():
        goal = start + row * columns + column
        point = grid_point(probes[owner], guard, goal, deadline)
        if not point:
            continue
        before = (_states(probes, deadline, guard)[owner].get("receipt") or {}).get("command")
        click(probes[owner], guard, deadline, *point, "LEFT")
        until = time.monotonic() + 8
        while time.monotonic() < until:
            states = _states(probes, deadline, guard)
            place = shared_place(states, identity)
            if place == (goal, 1):
                evidence["roof_walk"] = {"from": start, "to": goal, "point": point}
                return goal
            receipt = states[owner].get("receipt") or {}
            if receipt.get("command") != before and receipt.get("status") in TERMINAL_REFUSALS:
                evidence.setdefault("refused_walks", []).append(receipt)
                break
            time.sleep(0.2)
        place = shared_place(_states(probes, deadline, guard), identity)
        if place != (start, 1):
            raise SmokeFailure(f"a click on roof tile {goal} brought the merc to {place}")
    raise SmokeFailure(f"no roof tile around {start} could be walked to by a click")


def path_blocked_said(probe, guard, before, deadline):
    """The player's own message lines gain stock's "Path Blocked"."""
    until = min(deadline, time.monotonic() + 5)
    while refusal_lines(messages(probe, guard, deadline), PATH_BLOCKED) <= before:
        if time.monotonic() > until:
            raise SmokeFailure(f"no {PATH_BLOCKED!r} for the player: {messages(probe, guard, deadline).get('lines')}")
        time.sleep(0.1)


def press_j(probes, guard, owner, identity, level, deadline, evidence):
    """J until the server applies it (a merc still settling is refused), then
    wait for both clients to show the merc on `level`."""
    for attempt in range(8):
        reply = probes[owner].receive(probes[owner].send("TRAVERSE", *identity, 0), ("traverse", "error"),
                                      deadline, guard)
        evidence.setdefault("replies", []).append(reply)
        if reply.get("kind") != "traverse" or not reply.get("submitted"):
            raise SmokeFailure(f"the controller did not submit J: {reply}")
        outcome = None
        while outcome is None and time.monotonic() < deadline:
            receipt = _states(probes, deadline, guard)[owner].get("receipt") or {}
            if receipt.get("command") == reply["command"] and receipt.get("status") in (APPLIED, *TERMINAL_REFUSALS):
                outcome = receipt
            else:
                time.sleep(0.1)
        evidence.setdefault("receipts", []).append(outcome)
        if outcome and outcome.get("status") == APPLIED:
            return wait_place(probes, guard, identity, lambda place: place[1] == level, deadline,
                              f"on level {level}")
        time.sleep(1.0)
    raise SmokeFailure(f"J was never applied: {evidence.get('receipts')}")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("climb probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-climb-"))
    print(f"Installed climb logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "peaceful_roof_climb_up_and_down", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients)
        probes = [_Probe(client) for client in clients]
        seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
        deadline = time.monotonic() + timeout
        while not _secured_marker_sectors(server):
            if time.monotonic() > deadline:
                raise SmokeFailure("the seeded A9 victory never secured the sector")
            time.sleep(0.2)
        time.sleep(3)
        states = _states(probes, deadline, guard)
        owner = 0
        merc = next((tuple(actor) for actor in states[owner]["assigned"]
                     if _actor(states[owner], tuple(actor))["life"] > 0), None)
        if not merc:
            raise SmokeFailure("the player has no living merc")
        evidence["merc"] = list(merc)
        select_by_the_head(probes, guard, owner, [tuple(actor) for actor in states[owner]["assigned"]
                           if _actor(states[owner], tuple(actor))["life"] > 0], deadline, evidence)
        trigger = run / "server" / "climb-trigger.request"
        trigger.write_text(f"{merc[0]} {merc[1]}\n", encoding="ascii")
        trigger.rename(run / "server" / "climb-trigger.txt")
        wait_for_marker(server, "[co-op entry test] climb site", timeout)
        site = climb_site(log_text(server), merc)
        if site is None:
            raise SmokeFailure("the host found no roof to climb near the merc")
        evidence["site"] = site
        wait_place(probes, guard, merc, lambda place: place == (site, 0), deadline, f"below the roof at {site}")
        time.sleep(1.5)
        player = probes[owner]
        # The view starts wherever the selected merc is: the ground.
        for _ in states[owner]["assigned"]:
            if player.receive(player.send("INVENTORY_UI"), ("inventory_ui", "error"), deadline, guard).get("actor") == list(merc):
                break
            press(player, guard, "SPACE", deadline)
            time.sleep(0.3)
        wait_view(player, guard, 0, deadline, "with the merc on the ground")
        feet_mean_own_tile(player, guard, merc, site, deadline)
        evidence["up"] = press_j(probes, guard, owner, merc, 1, deadline, evidence)
        wait_view(player, guard, 1, deadline, "after the climb")
        time.sleep(1.5)
        feet_mean_own_tile(player, guard, merc, evidence["up"][0], deadline)
        top = walk_on_the_roof(probes, guard, owner, merc, deadline, evidence)
        beside = evidence.get("refused_walks", [])
        if any(receipt["reason"] != NO_PATH_REASON for receipt in beside):
            raise SmokeFailure(f"a walk off the roof was not refused for want of a path: {beside}")
        if beside:
            path_blocked_said(player, guard, 0, deadline)
        time.sleep(1.0)
        feet_mean_own_tile(player, guard, merc, top, deadline)
        picture(player, guard, deadline)
        # The ground again: the merc stays where it is, whatever is clicked there.
        press(player, guard, "TAB", deadline)
        wait_view(player, guard, 0, deadline, "after Tab")
        picture(player, guard, deadline)
        point = grid_point(player, guard, evidence["up"][0], deadline)
        if not point:
            raise SmokeFailure("the ground below the roof's edge is not in view")
        said = refusal_lines(messages(player, guard, deadline), PATH_BLOCKED)
        click(player, guard, deadline, *point, "LEFT")
        path_blocked_said(player, guard, said, deadline)
        time.sleep(3.0)
        if shared_place(_states(probes, deadline, guard), merc) != (top, 1):
            raise SmokeFailure("a click on the ground moved the merc on the roof")
        press(player, guard, "TAB", deadline)
        wait_view(player, guard, 1, deadline, "after Tab again")
        back = grid_point(player, guard, evidence["up"][0], deadline)
        if not back:
            raise SmokeFailure("the roof's edge is not in view")
        click(player, guard, deadline, *back, "LEFT")
        wait_place(probes, guard, merc, lambda place: place == (evidence["up"][0], 1), deadline, "back at the roof's edge")
        time.sleep(1.5)
        evidence["down"] = press_j(probes, guard, owner, merc, 0, deadline, evidence)
        wait_view(player, guard, 0, deadline, "after the climb down")
        if view_level(probes[1 - owner], guard, deadline) != 0:
            raise SmokeFailure("the other player's view went up along")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: merc {merc[0]}:{merc[1]} climbed onto the roof at {site}, walked to {top} there with a click, "
              "stayed on it while the player looked at the ground with Tab, and climbed back down; the view went along "
              "and both clients showed each level.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed climb failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "climb-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
