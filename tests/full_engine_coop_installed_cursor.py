#!/usr/bin/env python3
"""Installed cursors: the stock cursor for what a click would do.

Two clients win the starter battle (seeded) and A9 stays loaded for peaceful
play. On client A, with the mouse over the map, the tactical view shows the
walk cursor; R (stock's run) switches it to the run cursor and back; a right-click
(stock's action cursor, with the merc's gun) shows the target cursor and Esc
ends it; over the TEAM panel it is the plain arrow. In real time out of
combat neither the walk nor the target cursor carries stock's AP number or
chance bar (slice 8). Queued key and mouse input, a set mouse position and
the cursor the Screen chose, not painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_camera import press

ROOT = Path(__file__).resolve().parents[1]
# FullEngineCoopClientCursor
(NORMAL, WALK, RUN, TARGET, PUNCH, KNIFE, THROW, DOOR, AID, TALK, EXIT_GRID, LOOK, PICKUP, PICKUP_COMBAT,
 HELD_ITEM, EXIT_NORTH, EXIT_EAST, EXIT_SOUTH, EXIT_WEST, NO_EXIT_NORTH, NO_EXIT_EAST, NO_EXIT_SOUTH, NO_EXIT_WEST,
 CONFIRM_EXIT_NORTH, CONFIRM_EXIT_EAST, CONFIRM_EXIT_SOUTH, CONFIRM_EXIT_WEST,
 MAP_FOOT, MAP_CONFIRM, AID_ACTIVE, TALK_NOBODY, WAITING, HAND_ITEM, HAND_ITEM_IDLE,
 MAP_BULLSEYE, MILITIA_TILE, HIDDEN, PLACE, JUMP, NO_USE, EXCHANGE) = range(41)
# Stock directions, N = 0 clockwise: (columns, rows) per step.
STEPS = {0: (0, -1), 1: (1, -1), 2: (1, 0), 3: (1, 1), 4: (0, 1), 5: (-1, 1), 6: (-1, 0), 7: (-1, -1)}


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


def cursor_reply(probe, guard, deadline):
    reply = probe.receive(probe.send("CURSOR"), ("cursor", "error"), deadline, guard)
    if reply.get("kind") != "cursor":
        raise SmokeFailure(f"the client did not report its cursor: {reply}")
    return reply


def cursor_of(probe, guard, deadline):
    return cursor_reply(probe, guard, deadline)["cursor"]


def wait_cursor(probe, guard, deadline, wanted, within=10):
    """Polls until the Screen chose `wanted` (each read keeps the run's deadline)."""
    until = min(deadline, time.monotonic() + within)
    seen = None
    while time.monotonic() < until:
        seen = cursor_of(probe, guard, deadline)
        if seen == wanted:
            return seen
        time.sleep(0.1)
    raise SmokeFailure(f"the tactical view showed cursor {seen}, not {wanted}")


def click(probe, guard, deadline, x, y, button, alt=False):
    """One mouse click (LEFT or RIGHT, Alt held when asked) at (x, y), queued for the tactical Screen."""
    args = [x, y, button] + (["ALT"] if alt else [])
    reply = probe.receive(probe.send("CLICK", *args), ("click", "error"), deadline, guard)
    if reply.get("kind") != "click" or not reply.get("queued"):
        raise SmokeFailure(f"the {button} click at ({x}, {y}) was not queued: {reply}")
    return reply


def wheel(probe, guard, deadline, x, y, direction, alt=False):
    """One mouse-wheel step (UP or DOWN, Alt held when asked) at (x, y)."""
    args = [x, y, direction] + (["ALT"] if alt else [])
    reply = probe.receive(probe.send("WHEEL", *args), ("wheel", "error"), deadline, guard)
    if reply.get("kind") != "wheel" or not reply.get("queued"):
        raise SmokeFailure(f"the wheel step {direction} at ({x}, {y}) was not queued: {reply}")
    return reply


def wait_selected(probe, guard, deadline, wanted, within=10):
    """Polls until the Screen's selected merc satisfies `wanted`."""
    until = min(deadline, time.monotonic() + within)
    selected = None
    while time.monotonic() < until:
        selected = tuple(cursor_reply(probe, guard, deadline).get("selected", ()))
        if wanted(selected):
            return selected
        time.sleep(0.1)
    raise SmokeFailure(f"the selected merc stayed {selected}")


def look_turn(probes, guard, deadline):
    """Stock's look cursor: L raises it, and a click on a tile three steps
    opposite the merc's facing turns him toward it on both clients. Returns
    the merc, the old and the new direction."""
    probe = probes[0]
    selected = tuple(cursor_reply(probe, guard, deadline)["selected"])
    state = _states(probes, deadline, guard)[0]
    actor = next(a for a in state["actors"] if (a["slot"], a["inc"]) == selected)
    want = (actor["direction"] + 4) % 8
    dx, dy = STEPS[want]
    columns = state["columns"]
    target = actor["grid"] + 3 * dy * columns + 3 * dx
    reply = probe.receive(probe.send("CENTER", actor["grid"]), ("center", "error"), deadline, guard)
    if reply.get("kind") != "center" or not reply.get("centred"):
        raise SmokeFailure(f"the camera could not be put on the merc: {reply}")
    point = None
    until = min(deadline, time.monotonic() + 15)
    while time.monotonic() < until and point is None:
        reply = probe.receive(probe.send("GRID_POINT", target), ("grid_point", "error"), deadline, guard)
        point = tuple(reply["point"]) if reply.get("found") else None
        time.sleep(0.2)
    if point is None:
        raise SmokeFailure(f"the tile {target} beside the merc never showed on the map view")
    mouse_at(probe, guard, deadline, *point)
    press(probe, guard, deadline, "L")
    wait_cursor(probe, guard, deadline, LOOK)
    click(probe, guard, deadline, *point, "LEFT")
    until = min(deadline, time.monotonic() + 20)
    while time.monotonic() < until:
        directions = {next(a for a in s["actors"] if (a["slot"], a["inc"]) == selected)["direction"]
                      for s in _states(probes, deadline, guard)}
        if directions == {want}:
            return [list(selected), actor["direction"], want]
        time.sleep(0.1)
    raise SmokeFailure(f"the look click did not turn merc {selected} to {want} on both clients: {directions}")


def bare_cursor(probe, guard, deadline):
    """The cursor reply when it carries no number and no bar (real time, out of
    combat, nothing locked); fails otherwise."""
    reply = cursor_reply(probe, guard, deadline)
    decoration = reply.get("decoration") or {}
    if (decoration.get("number") or {}).get("shown") or (decoration.get("bar") or {}).get("shown"):
        raise SmokeFailure(f"the real-time cursor {reply.get('cursor')} carries a decoration: {decoration}")
    return reply


def mouse_at(probe, guard, deadline, x, y):
    reply = probe.receive(probe.send("MOUSE_AT", x, y), ("mouse_at", "error"), deadline, guard)
    if reply.get("kind") != "mouse_at":
        raise SmokeFailure(f"the mouse could not be placed: {reply}")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("cursor probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-cursor-"))
    print(f"Installed cursor logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "peaceful_sector_cursor_per_action", "seeded_native_fixture": False,
                "physical_input_verified": False, "queued_key_input": True, "paint_verified": False,
                "passed": False, "steps": []}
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
        probe = probes[0]
        steps = evidence["steps"]
        layout = cursor_reply(probe, guard, deadline)
        width, height = layout["screen"]
        evidence["screen"], evidence["viewport_bottom"] = layout["screen"], layout["viewport_bottom"]
        map_point = (width // 2, layout["viewport_bottom"] // 2)
        mouse_at(probe, guard, deadline, *map_point)
        steps.append(("mouse over the map", wait_cursor(probe, guard, deadline, WALK)))
        steps.append(("real time: the walk cursor bare", bare_cursor(probe, guard, deadline)["decoration"]))
        # Stock's wheel in the move cursor: down selects the next merc, up the
        # previous one.
        first = tuple(cursor_reply(probe, guard, deadline)["selected"])
        wheel(probe, guard, deadline, *map_point, "DOWN")
        following = wait_selected(probe, guard, deadline, lambda selected: selected != first)
        wheel(probe, guard, deadline, *map_point, "UP")
        wait_selected(probe, guard, deadline, lambda selected: selected == first)
        steps.append(("wheel down: next merc, wheel up: back", [list(first), list(following)]))
        steps.append(("L and a click: the merc turns toward the tile", look_turn(probes, guard, deadline)))
        mouse_at(probe, guard, deadline, *map_point)
        wait_cursor(probe, guard, deadline, WALK)
        press(probe, guard, deadline, "R")
        steps.append(("R: run", wait_cursor(probe, guard, deadline, RUN)))
        press(probe, guard, deadline, "R")
        steps.append(("R again: walk", wait_cursor(probe, guard, deadline, WALK)))
        click(probe, guard, deadline, *map_point, "RIGHT")
        steps.append(("right-click: the gun's action cursor", wait_cursor(probe, guard, deadline, TARGET)))
        steps.append(("real time: the target cursor bare", bare_cursor(probe, guard, deadline)["decoration"]))
        press(probe, guard, deadline, "ESC")
        steps.append(("Esc: done aiming", wait_cursor(probe, guard, deadline, WALK)))
        mouse_at(probe, guard, deadline, 100, (layout["viewport_bottom"] + height) // 2)
        steps.append(("mouse over the TEAM panel", wait_cursor(probe, guard, deadline, NORMAL)))
        # Aiming a gun with no enemy in view used to fail the control feedback
        # and drop the tactical view every frame.
        failures = [line for line in log_text(clients[0]).splitlines()
                    if "passive native tactical interface failed" in line]
        evidence["interface_failures"] = failures[:5]
        if failures:
            raise SmokeFailure(f"the tactical view failed while aiming: {failures[0]}")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print("PASS: client A's tactical cursor followed the action: walk over the map (the wheel selected the next "
              "merc and back; L and a click turned him), run with R, target "
              "after a right-click (stock's action cursor), walk again after Esc, the plain arrow over the TEAM "
              "panel; in real time neither the walk nor the target cursor carried a number or a bar.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed cursor failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "cursor-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
