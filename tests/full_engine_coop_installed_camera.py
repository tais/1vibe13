#!/usr/bin/env python3
"""Installed camera: the arrow keys scroll the map, / centres on the merc again.

Two clients win the starter battle (seeded) and A9 stays loaded for peaceful
play. On client A a right-arrow key press (queued for the shipping tactical
Screen, as a keyboard would) scrolls the view: the render centre moves right on
screen (world x up, y down), no merc moves and no command is sent (stock arrow
keys scroll; moving is a click). Stock's / brings the view back to the selected
merc, where it started. Queued key input and the renderer's centre, not
painted pixels.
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
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_turn_banner import own_positions

ROOT = Path(__file__).resolve().parents[1]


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


def camera(probe, guard, deadline):
    reply = probe.receive(probe.send("CAMERA"), ("camera", "error"), deadline, guard)
    return tuple(reply["center"]) if reply.get("kind") == "camera" and reply.get("ready") else None


def scrolled_right(before, after):
    """Screen right in JA2's isometric view: world x grows and y shrinks."""
    return after is not None and after[0] > before[0] and after[1] < before[1]


def press(probe, guard, deadline, name):
    reply = probe.receive(probe.send("TACTICAL_KEY", name), ("tactical_key", "error"), deadline, guard)
    if reply.get("kind") != "tactical_key" or not reply.get("queued"):
        raise SmokeFailure(f"the {name} key was not queued: {reply}")


def wait_camera(probe, guard, deadline, predicate, within=None):
    """Polls the camera until `predicate` holds or `within` seconds pass (each
    read keeps the run's own deadline). Returns the last centre seen."""
    until = deadline if within is None else min(deadline, time.monotonic() + within)
    last = None
    while time.monotonic() < until:
        last = camera(probe, guard, deadline)
        if last is not None and predicate(last):
            return last
        time.sleep(0.1)
    return last


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("camera probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-camera-"))
    print(f"Installed camera logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "peaceful_sector_arrow_scroll_and_home", "seeded_native_fixture": False,
                "physical_input_verified": False, "queued_key_input": True, "paint_verified": False,
                "passed": False}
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
        owner = probes[0]
        start = _states(probes, deadline, guard)[0]
        positions = own_positions(start)
        previous = (start.get("receipt") or {}).get("command", 0)
        before = wait_camera(owner, guard, deadline, lambda centre: True)
        if before is None:
            raise SmokeFailure("client A's tactical view never reported its camera")
        evidence["before"] = list(before)
        press(owner, guard, deadline, "RIGHT")
        after = wait_camera(owner, guard, deadline, lambda centre: scrolled_right(before, centre), within=15)
        evidence["after_right"] = list(after) if after else None
        if not scrolled_right(before, after):
            raise SmokeFailure(f"the right arrow did not scroll the view right: {before} -> {after}")
        time.sleep(1.5)
        state = _states(probes, deadline, guard)[0]
        moved = {f"{a[0]}:{a[1]}": (grid, own_positions(state).get(a)) for a, grid in positions.items()
                 if own_positions(state).get(a) not in (None, grid)}
        receipt = state.get("receipt") or {}
        if moved or receipt.get("command", 0) > previous:
            raise SmokeFailure(f"the arrow key moved a merc or sent a command: {moved} {receipt}")
        press(owner, guard, deadline, "SLASH")
        back = wait_camera(owner, guard, deadline, lambda centre: centre == before, within=15)
        evidence["after_home"] = list(back) if back else None
        if back != before:
            raise SmokeFailure(f"/ did not bring the view back to the selected merc: {before} -> {back}")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: the right arrow scrolled client A's view {before} -> {after} with no merc moved and no "
              f"command sent; / brought it back to {back}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed camera failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "camera-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
