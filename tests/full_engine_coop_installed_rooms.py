#!/usr/bin/env python3
"""Installed roofs: a room the team has looked into loses its roof on both clients.

Two clients win the starter battle (seeded) and stay in A9. Client A walks a
merc into a house nobody has looked into. Before the walk both clients draw
that room's roof; afterwards both have taken it off, every other room the
server lists as seen has none either, and every room it does not list still
has its own. Client B is then killed and comes back: its fresh map must show
the same rooms open.

The counts are read from the client's drawn map (roof pieces hidden by stock's
RemoveRoomRoof), not from the server. Screenshots before and after are kept
for a person to look at. Until now no roof ever went, and nobody in a house
could be seen.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import paired_query, qualification_guard
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_npc_dialogue import find_actor, walk_onto
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
MAXIMUM_ROOMS_TRIED = 8


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=240)
    parser.add_argument("--room", type=int, help="enter this room of A9 instead of the nearest one")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.room is not None and not 1 <= args.room <= 65529:
        parser.error("room must be 1..65529")
    return args


def read_rooms(record):
    """{room: {tiles, drawn, taken, grids}} of a client's drawn map."""
    return {number: {"tiles": tiles, "drawn": drawn, "taken": taken, "grids": grids}
            for number, tiles, drawn, taken, grids in record.get("rooms", [])}


def wrong_roofs(record):
    """Rooms whose roof does not match the server's list: seen ones still
    covered, unseen ones already open."""
    seen, rooms = set(record.get("seen", [])), read_rooms(record)
    return {"covered": sorted(room for room, entry in rooms.items() if room in seen and entry["drawn"]),
            "open": sorted(room for room, entry in rooms.items() if room not in seen and entry["taken"])}


def distance(columns, a, b):
    return max(abs(a // columns - b // columns), abs(a % columns - b % columns))


def candidates(record, columns, merc):
    """Unseen rooms with a roof, the nearest to the merc first."""
    seen = set(record["seen"])
    rooms = [(min(distance(columns, merc, grid) for grid in entry["grids"]), number, entry["grids"])
             for number, entry in read_rooms(record).items()
             if number not in seen and entry["drawn"] and entry["grids"]]
    return [(number, sorted(grids, key=lambda grid: distance(columns, merc, grid)))
            for _, number, grids in sorted(rooms)]


def wait_rooms(probes, guard, timeout, what, wanted=lambda records: True):
    """Both clients' rooms once they agree with the server's list and `wanted` holds."""
    deadline = time.monotonic() + timeout
    records = []
    while time.monotonic() < deadline:
        records = paired_query(probes, "ROOMS", "rooms", deadline, guard)
        if all(record["ready"] and record["bound"] for record in records) and \
                len({tuple(record["seen"]) for record in records}) == 1 and \
                not any(any(wrong_roofs(record).values()) for record in records) and wanted(records):
            return records
        time.sleep(0.25)
    raise SmokeFailure(f"{what}: " + json.dumps([{"bound": record.get("bound"), "seen": record.get("seen"),
                                                  **wrong_roofs(record)} for record in records]))


def screenshots(probes, guard, timeout, grid):
    """Every client's view of the tile, as the engine presents it."""
    for probe in probes:
        deadline = time.monotonic() + timeout
        probe.receive(probe.send("CENTER", grid), ("center", "error"), deadline, guard)
    time.sleep(1)
    for probe in probes:
        reply = probe.receive(probe.send("SCREENSHOT"), ("screenshot", "error"), time.monotonic() + timeout, guard)
        if not reply.get("requested"):
            raise SmokeFailure(f"{probe.managed.name}: no screenshot was taken: {reply}")
    time.sleep(1)


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the rooms probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-rooms-"))
    print(f"Installed rooms logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seen_rooms_lose_their_roof", "seeded_native_fixture": True,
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
        before = wait_rooms(probes, guard, 30, "the clients' roofs never matched the server's list")
        evidence["seen_before"] = before[0]["seen"]
        evidence["rooms"] = len(before[0]["rooms"])
        states = _states(probes, time.monotonic() + timeout, guard)
        identity = tuple(states[0]["assigned"][0])
        evidence["tried"] = []
        merc = find_actor(states[0], lambda a: (a["slot"], a["inc"]) == identity)
        offered = [entry for entry in candidates(before[0], states[0]["columns"], merc["grid"])
                   if args.room in (None, entry[0])]
        for number, grids in offered[:MAXIMUM_ROOMS_TRIED]:
            screenshots(probes, guard, timeout, grids[0])
            merc = find_actor(_states(probes, time.monotonic() + timeout, guard)[0],
                              lambda a: (a["slot"], a["inc"]) == identity)
            try:
                tile = walk_onto(probes, guard, 0, merc, grids[:3], timeout)
            except SmokeFailure as error:
                evidence["tried"].append([number, str(error)])
                continue
            evidence["entered"] = {"room": number, "tile": tile}
            break
        else:
            raise SmokeFailure(f"no house could be entered: {evidence['tried']}")
        after = wait_rooms(probes, guard, 30, f"room {number} was entered but its roof did not go on both clients",
                           lambda records: all(number in record["seen"] for record in records))
        opened = [read_rooms(record)[number] for record in after]
        evidence["opened"] = [{key: room[key] for key in ("tiles", "drawn", "taken")} for room in opened]
        if any(room["drawn"] or not room["taken"] for room in opened):
            raise SmokeFailure(f"room {number} has no roof piece that went: {evidence['opened']}")
        evidence["seen_after"] = after[0]["seen"]
        evidence["still_covered"] = sum(1 for room in read_rooms(after[0]).values() if room["drawn"])
        if not evidence["still_covered"]:
            raise SmokeFailure("no unseen room is left with a roof, so the test cannot tell them apart")
        screenshots(probes, guard, timeout, tile)

        # Client B is gone and comes back with its own state folder.
        ProcessSupervisor._request_stop(clients[1], True)
        clients[1].process.wait(timeout=30)
        clients[1].close_log()
        returned = supervisor.start("client-b-again", client_command(client_exe, run / "client-b-state", port),
                                    run / "client-b", environment, driven=True)
        clients = [clients[0], returned]
        wait_for_markers([(returned, READY_MARKER), (returned, TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]
        again = wait_rooms(probes, guard, 30, "the returned client's roofs never matched the server's list",
                           lambda records: all(number in record["seen"] for record in records))
        evidence["seen_by_returned"] = again[1]["seen"]
        screenshots([probes[1]], guard, timeout, tile)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: a merc walked into room {number} and its roof ({opened[0]['taken']} pieces) went on both clients; "
              f"{evidence['still_covered']} unseen rooms kept theirs; a client that came back saw the same "
              f"{len(evidence['seen_by_returned'])} rooms open.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed rooms failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "rooms-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
