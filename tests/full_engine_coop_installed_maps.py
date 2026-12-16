#!/usr/bin/env python3
"""Installed: every map of the game can be shown by the co-op client.

A battle or a visit needs the sector's map on both clients. A map the client
cannot build leaves the players in front of an empty screen while the server
waits for them, and which maps those are depends on the installed files, not on
what the campaign happened to visit. Two clients win the starter battle (seeded)
and go back to the map; one of them then reads and builds every map file a
sector of Arulco can have, surface and underground, with the code a battle uses
(MAPCHECK). Required: every file that exists is built. Nothing is painted.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_drassen_leg import Leg
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
BUILT = "success"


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


def map_files():
    """The names GetMapFileName can make: a sector, its three levels below ground, the alternate map of each, and the
    palace's Meanwhile map."""
    names = [f"{row}{column}{level}{alternate}.DAT" for row in "ABCDEFGHIJKLMNOP" for column in range(1, 17)
             for level in ("", "_B1", "_B2", "_B3") for alternate in ("", "_A")]
    return names + ["P3_M.DAT"]


def map_problem(reply):
    """Why the client cannot show this map (empty when it can, or when there is no such file)."""
    if not reply["exists"]:
        return ""
    return reply["parsed"] if reply["parsed"] != BUILT else "" if reply["built"] == BUILT else reply["built"]


def check_maps(leg, probe):
    """Builds every map on this client; returns {file: reply} of those that exist."""
    found = {}
    for name in map_files():
        reply = probe.receive(probe.send("MAPCHECK", name), ("map_check", "error"), time.monotonic() + 60, leg.guard)
        if reply.get("kind") != "map_check":
            raise SmokeFailure(f"the client refused to check {name}: {reply}")
        if reply["exists"]:
            found[name] = reply
    return found


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the map probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-maps-"))
    print(f"Installed map logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "every_installed_map_builds_on_the_client", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}",
                        args.timeout_seconds)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], args.timeout_seconds)
        leg = Leg(server, clients, run, args.timeout_seconds, evidence)
        leg.win_here()
        maps = evidence["maps"] = check_maps(leg, leg.probes[0])
        bad = evidence["cannot_be_shown"] = {name: problem for name, reply in maps.items() if (problem := map_problem(reply))}
        if bad or len(maps) < 200:
            raise SmokeFailure(f"the client cannot show {len(bad)} of {len(maps)} maps: {bad}")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["passed"] = True
        crowded = evidence["left_out"] = {name: reply["left_out"] for name, reply in maps.items() if reply["left_out"]}
        print(f"PASS: the client built all {len(maps)} installed maps the way a battle does; in {len(crowded)} of them it "
              f"left out the objects that stand where another one does, as the native loader does: {crowded}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed map probe failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "maps-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
