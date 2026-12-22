#!/usr/bin/env python3
"""Installed loot on furniture: a click takes it from a table or an open container.

Two clients win the starter battle (seeded) and stay in A9. The test host lays a
first-aid kit and a knife on the nearest table (--mode table) or in the
cupboard that stands open in room 28 (--mode open), through stock's own
AddItemToPool. The merc's player then uses the mouse alone:

1. The marker floats at the height of the furniture, so the ground tile under it
   is another one. The hand shows there at once, without stock's pause for loot
   on the floor.
2. One click: the merc walks to the tile stock has a merc stand on for this
   furniture, stops beside it and takes the first item.
3. A click on the picture of the furniture, off the marker, takes the second
   item without a step.

Afterwards nothing is left there for either player, and the merc carries exactly
one more of each. Queued mouse input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_cursor import click, cursor_of, mouse_at, wait_selected
from full_engine_coop_installed_door_actions import near_door_tiles, owner_of
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_hover import actor_screen, inside
from full_engine_coop_installed_movement import _Probe, _actor, _states
from full_engine_coop_installed_npc_dialogue import walk_onto
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
SEEDED = re.compile(r"\[co-op entry test\] furniture loot seeded: mode=(table|open); actor=(\d+):(\d+); tile=(\d+); "
                    r"action=(\d+); height=(\d+); items=(\d+),(\d+)")
HANDS = (12, 13)        # FullEngineCoopClientCursor::Pickup, PickupCombat
HAND_WITHIN = 1.0       # seconds; stock's hand over the floor waits 1.5
MARKER_RADIUS = 8       # tiles: near enough to see, and to walk with one click


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--mode", choices=("table", "open"), default="table")
    parser.add_argument("--timeout-seconds", type=float, default=240)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def parse_seed(text):
    """The host's line about the loot it laid down, or None."""
    match = SEEDED.search(text)
    if not match:
        return None
    values = [int(value) for value in match.groups()[1:]]
    return {"mode": match.group(1), "actor": tuple(values[:2]), "tile": values[2], "action": values[3],
            "height": values[4], "items": values[5:]}


def steps(columns, a, b):
    """Rows and columns between two tiles."""
    return abs(a // columns - b // columns), abs(a % columns - b % columns)


def inventory_of(state, identity):
    matches = [entry for entry in state["inventories"] if tuple(entry["actor"]) == tuple(identity)]
    if len(matches) != 1:
        raise SmokeFailure(f"the client holds {len(matches)} inventories of merc {identity}")
    return matches[0]


def carried(inventory, items):
    """How many of each item the merc carries."""
    return [sum(slot["count"] for slot in inventory["slots"] if slot["item"] == item) for item in items]


def private_marker(inventory, tile):
    matches = [marker for marker in inventory["nearby_loot"]["markers"] if marker["grid"] == tile]
    return matches[0] if matches else None


def wait_marker(probe, guard, deadline, tile, wanted, what):
    """The drawn marker on `tile` once `wanted(marker)` holds."""
    until, reply = min(deadline, time.monotonic() + 20), {}
    while time.monotonic() < until:
        reply = probe.receive(probe.send("LOOT_UI"), ("loot_ui", "error"), deadline, guard)
        for marker in reply.get("markers", []):
            if marker["grid"] == tile and wanted(marker):
                return marker
        time.sleep(0.1)
    raise SmokeFailure(f"{what}: {json.dumps(reply)[:600]}")


def hand_at(probe, guard, deadline, point):
    """Seconds until the hand shows with the mouse on `point`."""
    started = time.monotonic()
    mouse_at(probe, guard, deadline, *point)
    seen = None
    while time.monotonic() - started < HAND_WITHIN:
        seen = cursor_of(probe, guard, deadline)
        if seen in HANDS:
            return round(time.monotonic() - started, 2)
        time.sleep(0.05)
    raise SmokeFailure(f"the mouse on the furniture at {point} shows cursor {seen}, not the hand")


def clear_points(points, boxes, margin=4):
    """The points no drawn person covers: a person under the mouse comes before the furniture, as in stock."""
    grown = [(box[0] - margin, box[1] - margin, box[2] + margin, box[3] + margin) for box in boxes]
    return [point for point in points if not any(inside(point, box) for box in grown)]


def wait_taken(probes, guard, deadline, owner, seed, before, taken):
    """Both clients' states once the merc carries `taken` more items than `before`."""
    until, now = min(deadline, time.monotonic() + 60), None
    while time.monotonic() < until:
        states = _states(probes, deadline, guard)
        now = carried(inventory_of(states[owner], seed["actor"]), seed["items"])
        if sum(now) - sum(before) == taken and states[owner]["outstanding"] == 0:
            return states, now
        time.sleep(0.1)
    raise SmokeFailure(f"the merc carries {now} of {seed['items']}, {before} before, and {taken} more were clicked; "
                       f"it stands on {_actor(states[owner], seed['actor'])['grid']}, receipt {states[owner].get('receipt')}")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the containers probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-containers-"))
    print(f"Installed containers logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": f"loot_on_furniture_{args.mode}", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_LOOT=args.mode))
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
        wait_for_marker(server, "[co-op entry test] furniture loot seeded", timeout)
        seed = parse_seed(log_text(server))
        if not seed or seed["mode"] != args.mode:
            raise SmokeFailure("the furniture loot seed line is malformed")
        evidence["seed"] = seed
        deadline = time.monotonic() + timeout
        states = _states(probes, deadline, guard)
        columns = states[0]["columns"]
        if seed["height"] <= 0 or sorted(steps(columns, seed["action"], seed["tile"])) != [0, 1]:
            raise SmokeFailure(f"the seeded loot does not lie on furniture a merc stands beside: {seed}")
        owner = owner_of(states, seed["actor"])
        probe = probes[owner]
        evidence["owner"] = owner

        # The merc sees loot within twelve tiles: go near it first, on foot.
        merc = _actor(states[owner], seed["actor"])
        if max(steps(columns, merc["grid"], seed["tile"])) > MARKER_RADIUS:
            near = [tile for tile in near_door_tiles(states[owner], merc["grid"], seed["action"])
                    if max(steps(columns, tile, seed["tile"])) > 1]
            evidence["walked_near"] = walk_onto(probes, guard, owner, merc, near, timeout,
                                                "no tile near the furniture could be reached")
            states = _states(probes, deadline, guard)
        start = _actor(states[owner], seed["actor"])["grid"]
        portrait = probe.receive(probe.send("PORTRAIT_POINT", *seed["actor"]), ("portrait_point", "error"), deadline, guard)
        if not portrait.get("found"):
            raise SmokeFailure(f"the TEAM panel does not show the merc's face: {portrait}")
        click(probe, guard, deadline, *portrait["point"], "LEFT")
        wait_selected(probe, guard, deadline, lambda selected: selected == seed["actor"])
        if not probe.receive(probe.send("CENTER", seed["tile"]), ("center", "error"), deadline, guard).get("centred"):
            raise SmokeFailure("the camera could not look at the furniture")
        time.sleep(0.5)

        # 1. The marker, the tile under it, and the hand.
        before = carried(inventory_of(states[owner], seed["actor"]), seed["items"])
        sent = private_marker(inventory_of(states[owner], seed["actor"]), seed["tile"])
        if not sent or not 1 <= sent["height"] <= 4 or sent["container"] != (args.mode == "open"):
            raise SmokeFailure(f"the server's marker does not say what the loot lies on: {sent}")
        marker = wait_marker(probe, guard, deadline, seed["tile"], lambda entry: not entry["in_reach"],
                             "the client draws no marker on the furniture")
        if marker["floor"] == seed["tile"]:
            raise SmokeFailure(f"the marker lies over its own ground tile, so a click there proves nothing: {marker}")
        evidence["marker"] = {**marker, "height": sent["height"], "container": sent["container"]}
        evidence["hand_after"] = [hand_at(probe, guard, deadline, (marker["x"], marker["y"]))]

        # 2. One click: the walk and the first item.
        click(probe, guard, deadline, marker["x"], marker["y"], "LEFT")
        states, now = wait_taken(probes, guard, deadline, owner, seed, before, 1)
        merc = _actor(states[owner], seed["actor"])
        if merc["grid"] == start or steps(columns, merc["grid"], seed["tile"]) not in ((0, 1), (1, 0)):
            raise SmokeFailure(f"the merc took the first item from tile {merc['grid']}, not from beside {seed['tile']}")
        beside = merc["grid"]
        evidence["first"] = {"from": start, "beside": beside, "carried": now}

        # 3. The picture of the furniture, off the marker: the second item, no step.
        marker = wait_marker(probe, guard, deadline, seed["tile"], lambda entry: entry["in_reach"],
                             "the rest of the loot is not in reach of the merc beside it")
        drawn = [actor_screen(probe, guard, deadline, (actor["slot"], actor["inc"])) for actor in states[owner]["actors"]]
        boxes = [reply["box"] for reply in drawn if reply]
        points = clear_points(marker["picture"], boxes)
        evidence["picture"] = {"points": marker["picture"], "people": boxes, "clear": points}
        if not points:
            raise SmokeFailure(f"no point on the furniture's picture is clear of people: {evidence['picture']}")
        point = points[len(points) // 2]
        evidence["hand_after"].append(hand_at(probe, guard, deadline, point))
        click(probe, guard, deadline, *point, "LEFT")
        states, now = wait_taken(probes, guard, deadline, owner, seed, before, 2)
        if [after - old for after, old in zip(now, before)] != [1, 1]:
            raise SmokeFailure(f"the merc carries {now} of {seed['items']}, {before} before: not one more of each")
        if any(_actor(state, seed["actor"])["grid"] != beside for state in states):
            raise SmokeFailure("the merc took a step for the second item")
        left = [inventory["actor"] for state in states for inventory in state["inventories"]
                if private_marker(inventory, seed["tile"])]
        if left and args.mode == "table":
            raise SmokeFailure(f"mercs {left} still see loot on the empty table")
        evidence["second"] = {"carried": now, "still_marked": left}
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: two clicks took both items {'out of an open cupboard' if args.mode == 'open' else 'from a table'} "
              f"on tile {seed['tile']} ({seed['height']} pixels high); the merc walked from {start} to {beside} for the "
              f"first and took no step for the second.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed containers failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "containers-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
