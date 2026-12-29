#!/usr/bin/env python3
"""Installed stock door click and door menu: pick a locked door with the mouse.

Two clients win the starter battle (seeded) and A9 stays loaded for peaceful
play. The test host locks the closed door nearest a player merc and gives that
merc a locksmith kit. The team sees only doors in sight, so the merc's owner
first walks it (ordinary MOVE) to a tile a few steps from the door where the
door shows. Then, as in stock: the mouse on the door shows the door cursor,
and a click walks the merc to it (the server applies the walk to the door's
action tile, 11.9); once he stands there the client clicks again,
the server answers "locked" and stock's door menu opens beside the click; a
click on its Lockpick row runs the stock animated lockpick, and a failed
attempt is retried the same way (click, "locked", menu), as a player would,
until the lock opens. Out of combat stock's successful lockpick also opens the door, on both
clients; a last click on the open door closes it, on both clients. Seeded
fixture; queued mouse input and the menu's drawn rows, not physical OS input
or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_aid_walk import ui_message_gone
from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_cursor import DOOR, click, cursor_reply, mouse_at, wait_cursor
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _actor, _states, _wait_move
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
SEEDED = re.compile(r"\[co-op entry test\] locked door seeded: actor=(\d+):(\d+); door=(\d+); structure=(\d+); "
                    r"stand=(\d+); distance=(\d+); kit=(\d+)")
LOCKED = re.compile(r"\[co-op entry test\] seeded door locked=(-?\d)")
LOCKPICK = 3
DOOR_LOCKED = 22  # CoopTacticalIntentReceiptReason::DoorLocked
# RevisionMismatch and NotBaselineReady: the state was catching up; retry.
TRANSIENT_REASONS = (5, 9)
MAXIMUM_ATTEMPTS = 10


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


def parse_seed(text):
    """The test host's locked-door seed line, or None."""
    match = SEEDED.search(text)
    if not match:
        return None
    slot, incarnation, door, structure, stand, distance, kit = (int(value) for value in match.groups())
    return {"actor": (slot, incarnation), "door": door, "structure": structure, "stand": stand,
            "distance": distance, "kit": kit}


def lock_states(text):
    """Every lock state the test host reported for the seeded door, in order."""
    return [int(value) for value in LOCKED.findall(text)]


def door_point(probe, guard, deadline, grid):
    """Puts the camera on the door's tile and returns a screen point that a
    click resolves to it (test plumbing; a player scrolls there)."""
    reply = probe.receive(probe.send("CENTER", grid), ("center", "error"), deadline, guard)
    if reply.get("kind") != "center" or not reply.get("centred"):
        raise SmokeFailure(f"the camera could not be put on the door: {reply}")
    until = min(deadline, time.monotonic() + 15)
    while time.monotonic() < until:
        reply = probe.receive(probe.send("GRID_POINT", grid), ("grid_point", "error"), deadline, guard)
        if reply.get("found"):
            return tuple(reply["point"])
        time.sleep(0.2)
    raise SmokeFailure(f"the door's tile {grid} never showed on the map view: {reply}")


def raise_hand(probe, guard, deadline, point):
    """Stock's hand cursor, which alone finds an open door: the right button held over the battle opens the menu of
    ways to act, with its first button under the mouse; the hand is the middle button of the lowest row. False when
    the menu did not open (the merc is busy), so that no click lands on the ground."""
    probe.receive(probe.send("G_PRESS", *point, "RIGHT", 600), ("done", "error"), deadline, guard)
    if not cursor_reply(probe, guard, deadline).get("action_menu"):
        return False
    click(probe, guard, deadline, point[0] + 21, point[1] + 40, "LEFT")
    return True


def door_menu(probe, guard, deadline, door, within=15):
    """Polls until stock's door menu is open on `door`; returns it."""
    until = min(deadline, time.monotonic() + within)
    reply = {}
    while time.monotonic() < until:
        reply = probe.receive(probe.send("DOOR_MENU"), ("door_menu", "error"), deadline, guard)
        if reply.get("open") and reply.get("door") == door:
            return reply
        time.sleep(0.1)
    raise SmokeFailure(f"stock's door menu never opened on door {door}: {reply}")


UNLOCK = 6  # HANDLE_DOOR_UNLOCK: stock's key row
OK_HAND = 13  # FullEngineCoopClientCursor::PickupCombat, the hand cursor over what it can use


def greyed_menu(probe, guard, deadline, door, within=15):
    """Stock greys the rows the merc cannot use (11.22): polls until the
    authority's availability shows on the open menu; returns it."""
    until = min(deadline, time.monotonic() + within)
    reply = {}
    while time.monotonic() < until:
        reply = probe.receive(probe.send("DOOR_MENU"), ("door_menu", "error"), deadline, guard)
        if reply.get("open") and reply.get("door") == door and reply.get("availability_known"):
            return reply
        time.sleep(0.1)
    raise SmokeFailure(f"stock's door menu never showed which rows the merc can use: {reply}")


def row_disabled(menu, action):
    return next(row[6] for row in menu["rows"] if row[0] == action) == 1


def check_greyed(probes, guard, deadline, probe, owner, door, evidence):
    """Stock greys what the merc cannot try (11.22): the kit's Lockpick is
    live; a greyed row (the key row, without a key) ignores a click and the
    menu stays. Returns the menu."""
    menu = greyed_menu(probe, guard, deadline, door)
    evidence["greyed"] = [row[0] for row in menu["rows"] if row[6]]
    if row_disabled(menu, LOCKPICK):
        raise SmokeFailure(f"the Lockpick row is greyed although the merc carries a kit: {menu}")
    if row_disabled(menu, UNLOCK):
        before = (_states(probes, deadline, guard)[owner].get("receipt") or {}).get("command", 0)
        click(probe, guard, deadline, *row_point(menu, UNLOCK), "LEFT")
        quiet = time.monotonic() + 1.5
        while time.monotonic() < quiet:
            state = _states(probes, deadline, guard)[owner]
            if state["outstanding"] or (state.get("receipt") or {}).get("command", 0) > before:
                raise SmokeFailure("a click on the greyed key row sent a door action")
            time.sleep(0.1)
        menu = door_menu(probe, guard, deadline, door)
        evidence["greyed_click_ignored"] = True
    return menu


def row_point(menu, action):
    """The centre of the menu row that sends `action`."""
    for row in menu["rows"]:
        if row[0] == action:
            if row[5] == 0:
                raise SmokeFailure(f"the menu row for action {action} has no label: {menu}")
            return ((row[1] + row[3]) // 2, (row[2] + row[4]) // 2)
    raise SmokeFailure(f"the door menu has no row for action {action}: {menu}")


def wait_receipt(probes, guard, deadline, owner, previous, within=20):
    """The owner's next command receipt after `previous` once it is final and
    nothing is outstanding (the client resends a command refused only because
    its view was behind; the last receipt of that chain counts)."""
    until = min(deadline, time.monotonic() + within)
    while time.monotonic() < until:
        state = _states(probes, deadline, guard)[owner]
        receipt = state.get("receipt") or {}
        if (receipt.get("command", 0) > previous and receipt.get("status") in (2, 3, 4, 5) and
                state.get("outstanding") == 0):
            return receipt
        time.sleep(0.1)
    raise SmokeFailure(f"no final receipt after command {previous}")


def wait_door(probes, guard, deadline, grid, open_, within=20):
    """Waits until both clients show the door on `grid` open (or closed). A
    door's structure changes as it opens and closes; its tile does not."""
    until = min(deadline, time.monotonic() + within)
    shown = []
    while time.monotonic() < until:
        shown = [[door[2] for door in state.get("doors", []) if door[0] == grid]
                 for state in _states(probes, deadline, guard)]
        if all(found == [open_] for found in shown):
            return
        time.sleep(0.2)
    raise SmokeFailure(f"the door on {grid} never showed {'open' if open_ else 'closed'} on both clients: {shown}")


def picture_of(probe, guard, deadline, tile):
    """What the client draws for the door, crate or cupboard on `tile`."""
    return probe.receive(probe.send("PICTURE", tile), ("picture", "error"), deadline, guard)


def door_images(probes, guard, deadline, grid, open_, within=10):
    """The image each client draws for the door once both draw it open (or closed)."""
    until, drawn = min(deadline, time.monotonic() + within), []
    while time.monotonic() < until:
        drawn = [picture_of(probe, guard, deadline, grid) for probe in probes]
        if all(picture.get("found") and picture["open"] == open_ for picture in drawn):
            return [picture["image"] for picture in drawn]
        time.sleep(0.2)
    raise SmokeFailure(f"the clients do not draw the door on {grid} {'open' if open_ else 'closed'}: {drawn}")


def pick_lock(probes, guard, deadline, server, owner, door, point, menu, evidence):
    """The door menu's Lockpick row picks the lock of the door or crate on `door`; a failed attempt is retried the
    same way: a click on it at `point` is answered "locked" and the menu opens again. `menu` is the menu when it is
    already open."""
    probe = probes[owner]
    for attempt in range(MAXIMUM_ATTEMPTS * 2):
        if len(evidence["attempts"]) >= MAXIMUM_ATTEMPTS:
            break
        if menu is None:
            previous = (_states(probes, deadline, guard)[owner].get("receipt") or {}).get("command", 0)
            click(probe, guard, deadline, *point, "LEFT")
            opened = wait_receipt(probes, guard, deadline, owner, previous)
            if transient(opened):
                # "State catching up; retry", as the command line says.
                evidence["transient"].append(opened)
                time.sleep(0.5)
                continue
            if opened.get("status") != 2 or opened.get("reason") != DOOR_LOCKED:
                raise SmokeFailure(f"the click on the locked door was not answered as locked: {opened}")
            menu = door_menu(probe, guard, deadline, door)
        if "greyed" not in evidence:
            menu = check_greyed(probes, guard, deadline, probe, owner, door, evidence)
        target = row_point(menu, LOCKPICK)
        shown, menu = menu, None
        previous = (_states(probes, deadline, guard)[owner].get("receipt") or {}).get("command", 0)
        click(probe, guard, deadline, *target, "LEFT")
        picked = wait_receipt(probes, guard, deadline, owner, previous)
        if transient(picked):
            evidence["transient"].append(picked)
            mouse_at(probe, guard, deadline, *point)
            time.sleep(0.5)
            continue
        evidence["attempts"].append({"menu": shown["rows"], "lockpick": target, "receipt": picked})
        if picked.get("status") != 3:
            raise SmokeFailure(f"the Lockpick row did not run the stock lockpick: {picked}")
        settle = time.monotonic() + 8
        while time.monotonic() < settle and lock_states(log_text(server))[-1:] != [0]:
            time.sleep(0.25)
        if lock_states(log_text(server))[-1:] == [0]:
            break
        mouse_at(probe, guard, deadline, *point)
    evidence["lock_states"] = lock_states(log_text(server))
    if evidence["lock_states"][-1:] != [0]:
        raise SmokeFailure(f"the lock never opened after {len(evidence['attempts'])} lockpick attempts: {evidence['attempts']}")
    if evidence["lock_states"][:1] != [1]:
        raise SmokeFailure(f"the door was not locked before the attempts: {evidence['lock_states']}")


def door_seen(state, grid):
    """True when the team's view lists the door on `grid` (doors in sight)."""
    return any(door[0] == grid for door in state.get("doors", []))


def near_door_tiles(state, merc, door, near=3, far=5):
    """Free ground tiles `near`..`far` steps (stock PythSpacesAway) from the
    door, nearest to the merc first: close enough to see the door, too far to
    use it without walking up."""
    columns, rows = state["columns"], state["rows"]
    occupied = {actor["grid"] for actor in state["actors"] if actor["level"] == 0 and actor["life"] > 0}
    row, column = divmod(door, columns)
    tiles = []
    for dr in range(-far, far + 1):
        for dc in range(-far, far + 1):
            r, c = row + dr, column + dc
            if 0 <= r < rows and 0 <= c < columns and near <= int((dr * dr + dc * dc) ** 0.5) <= far and \
                    r * columns + c not in occupied:
                tiles.append(r * columns + c)
    merc_row, merc_column = divmod(merc, columns)
    return sorted(tiles, key=lambda grid: ((grid // columns - merc_row) ** 2 + (grid % columns - merc_column) ** 2,
                                           grid))


def transient(receipt):
    """A refusal that only says the state was catching up: click again."""
    return receipt.get("status") == 2 and receipt.get("reason") in TRANSIENT_REASONS


def owner_of(states, identity):
    owners = [index for index, state in enumerate(states)
              if identity in {tuple(actor) for actor in state.get("assigned", [])}]
    if len(owners) != 1:
        raise SmokeFailure(f"the seeded merc {identity} must have exactly one owner: {owners}")
    return owners[0]


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("door-action probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-door-actions-"))
    print(f"Installed door-action logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_locked_door_stock_lockpick", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False, "attempts": []}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_LOCKED_DOOR="1"))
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
        wait_for_marker(server, "[co-op entry test] locked door seeded", timeout)
        seed = parse_seed(log_text(server))
        if not seed:
            raise SmokeFailure("the locked-door seed line is malformed")
        evidence["seed"] = seed
        identity = seed["actor"]

        # 1. Stock's door click from afar (11.9): the door cursor over the far
        # locked door; a click walks the merc to it (the server applies the
        # walk); once he stands there the client clicks again, the server
        # answers "locked" and stock's door menu opens.
        deadline = time.monotonic() + timeout
        states = _states(probes, deadline, guard)
        owner = owner_of(states, identity)
        evidence["owner"] = owner
        probe = probes[owner]
        if seed["distance"]:
            # The team sees only doors in sight: walk to a tile a few steps from
            # the door (not to it) where the door shows.
            evidence["near_walks"] = []
            start = _actor(states[owner], identity)["grid"]
            for tile in near_door_tiles(states[owner], start, seed["door"])[:10]:
                states = _states(probes, deadline, guard)
                request = probes[owner].send("MOVE", *identity, tile)
                reply = probes[owner].receive(request, "move", deadline, guard)
                if not reply.get("submitted") or not reply.get("command"):
                    continue
                result, _ = _wait_move(probes, guard, owner, reply["command"], identity, tile, states,
                                       min(deadline, time.monotonic() + 90))
                evidence["near_walks"].append([tile, result])
                if result != "applied":
                    continue
                settle = time.monotonic() + 5
                while time.monotonic() < settle and not door_seen(_states(probes, deadline, guard)[owner],
                                                                   seed["door"]):
                    time.sleep(0.2)
                if door_seen(_states(probes, deadline, guard)[owner], seed["door"]):
                    break
            else:
                raise SmokeFailure(f"no tile a few steps from the door showed it: {evidence['near_walks']}")
            states = _states(probes, deadline, guard)
        point = door_point(probe, guard, deadline, seed["door"])
        evidence["door_point"] = list(point)
        mouse_at(probe, guard, deadline, *point)
        wait_cursor(probe, guard, deadline, DOOR)
        evidence["transient"] = []
        menu = None
        if seed["distance"]:
            start = _actor(states[owner], identity)["grid"]
            evidence["selected"] = cursor_reply(probe, guard, deadline).get("selected")
            for _ in range(5):
                previous = (_states(probes, deadline, guard)[owner].get("receipt") or {}).get("command", 0)
                click(probe, guard, deadline, *point, "LEFT")
                walked = wait_receipt(probes, guard, deadline, owner, previous)
                if not transient(walked):
                    break
                evidence["transient"].append(walked)
                time.sleep(0.5)
            if walked.get("status") != 3:
                raise SmokeFailure(f"the click on the far door did not walk the merc to it: {walked}")
            # The walk, as both clients show it (diagnostics for the evidence).
            evidence["walk_trace"] = []
            watch = time.monotonic() + 30
            while time.monotonic() < watch:
                grids = [_actor(state, identity)["grid"] for state in _states(probes, deadline, guard)]
                if not evidence["walk_trace"] or evidence["walk_trace"][-1] != grids:
                    evidence["walk_trace"].append(grids)
                if grids[0] == grids[1] and grids[0] != start and len(evidence["walk_trace"]) > 1 and \
                        evidence["walk_trace"][-2] == grids:
                    break
                time.sleep(0.5)
            try:
                menu = door_menu(probe, guard, deadline, seed["door"], within=120)
            except SmokeFailure as error:
                final = _states(probes, deadline, guard)
                raise SmokeFailure(f"{error}; merc on {[_actor(state, identity)['grid'] for state in final]}, "
                                   f"selected {cursor_reply(probe, guard, deadline).get('selected')}, receipt "
                                   f"{final[owner].get('receipt')}, door seen {door_seen(final[owner], seed['door'])}")
            arrived = [_actor(state, identity)["grid"] for state in _states(probes, deadline, guard)]
            evidence["walk"] = {"from": start, "to": arrived, "receipt": walked}
            if len(set(arrived)) != 1 or arrived[0] == start:
                raise SmokeFailure(f"the merc did not walk to the door on both clients: {evidence['walk']}")
            # He now stands at the door: later clicks on it avoid his body.
            point = door_point(probe, guard, deadline, seed["door"])
            evidence["door_point_at_door"] = list(point)
        print(f"The merc stands at the locked door (grid {seed['door']}); picking the lock.", flush=True)

        # 2. The door menu's Lockpick row picks the lock.
        closed_images = door_images(probes, guard, deadline, seed["door"], False)
        pick_lock(probes, guard, deadline, server, owner, seed["door"], point, menu, evidence)

        # 3. Out of combat stock's successful lockpick also opens the door
        # (Handle Doors.cpp), on both clients. A click on the open door closes
        # it. The merc may still be finishing the animation; a click then is
        # refused, as stock ignores clicks while a merc is busy, so the player
        # clicks again a moment later. The refusal shows in stock's message box,
        # and as in stock a click while it is up only takes it away.
        wait_door(probes, guard, deadline, seed["door"], True)
        evidence["images"] = {"closed": closed_images, "open": door_images(probes, guard, deadline, seed["door"], True)}
        if any(image in closed_images for image in evidence["images"]["open"]):
            raise SmokeFailure(f"the open door still has the picture of the closed one: {evidence['images']}")
        # An ordinary click walks through an open door; the hand cursor closes it.
        on_door = picture_of(probe, guard, deadline, seed["door"])["points"]
        if not on_door:
            raise SmokeFailure("no point of the open door's picture is free")
        point = tuple(on_door[len(on_door) // 2])
        mouse_at(probe, guard, deadline, *point)
        time.sleep(0.5)
        evidence["cursor_over_open_door"] = cursor_reply(probe, guard, deadline).get("cursor")
        if evidence["cursor_over_open_door"] == DOOR:
            raise SmokeFailure("the ordinary cursor takes the open door")
        refused = []
        for _ in range(20):
            previous = (_states(probes, deadline, guard)[owner].get("receipt") or {}).get("command", 0)
            if not raise_hand(probe, guard, deadline, point):
                refused.append("no menu")
                time.sleep(0.5)
                continue
            mouse_at(probe, guard, deadline, *point)
            wait_cursor(probe, guard, deadline, OK_HAND)
            click(probe, guard, deadline, *point, "LEFT")
            try:
                opened = wait_receipt(probes, guard, deadline, owner, previous, within=4)
            except SmokeFailure:
                # As in stock a click while the merc talks only ends their line.
                if _states(probes, deadline, guard)[owner].get("outstanding"):
                    raise
                refused.append("no order")
                continue
            if opened.get("status") == 3:
                break
            if opened.get("status") != 2 or opened.get("reason") not in (12, *TRANSIENT_REASONS):
                raise SmokeFailure(f"the click on the unlocked door did not open it: {opened}")
            refused.append(opened)
            ui_message_gone(probe, guard, deadline)
            time.sleep(0.5)
        else:
            raise SmokeFailure(f"the open door never closed: {refused}")
        evidence["refused_while_busy"] = len(refused)
        wait_door(probes, guard, deadline, seed["door"], False)
        # It swings shut, picture by picture.
        until = min(deadline, time.monotonic() + 5)
        while (now := door_images(probes, guard, deadline, seed["door"], False)) != closed_images:
            if time.monotonic() > until:
                raise SmokeFailure(f"the closed door shows {now}, not its first picture again: {evidence['images']}")
            time.sleep(0.2)
        evidence["closed"] = opened
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: a click on the far locked door (door cursor) walked the merc to it and, once he stood "
              f"there, was answered with stock's door menu; its Lockpick row opened the lock after "
              f"{len(evidence['attempts'])} attempt(s) and stock opened the door on both clients; a last click "
              f"closed it on both clients.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed door actions failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "door-actions-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
