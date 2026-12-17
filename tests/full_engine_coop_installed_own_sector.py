#!/usr/bin/env python3
"""Installed: a squad can always fight its way out of its own sector.

Stock counts every enemy in a sector and lets no squad leave while one is left. Two
clients win the starter battle (seeded) and go back to the map. Then the test host:

1. lets the whole squad pass out. Stock's Tactical button must be refused: nobody
   could be commanded in the sector, and the server used to stop there;
2. treats the squad and puts a garrison and two army groups in its sector, as if
   they had come while nobody looked. Travel is refused, as in stock. The Tactical
   button must lead into the battle, as in stock: it used to be refused as well, so
   the squad could never leave. In the battle one merc is shot dead while ducking down
   to cower: the fall was refused in that half second, and the merc stayed in the squad
   at zero health, neither alive nor dead. After the win (seeded) nobody may be counted
   there any more, though several groups stood in one sector, and the squad must travel
   on without the dead merc.

The server then stops with a clean checkpoint. Nothing is painted.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import query, send_travel, wait_ui
from full_engine_coop_installed_exit_grid import tactical_counts, wait_tactical
from full_engine_coop_installed_map_time import press_exit
from full_engine_coop_installed_movement import _Probe
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_sectors import arrange
from full_engine_coop_installed_tour import TourLeg
from full_engine_coop_installed_travel_refusal import answer_refusal

ROOT = Path(__file__).resolve().parents[1]
HOME, NEXT = [9, 1], [10, 1]  # A9 and A10
ENTER_SECTOR, APPLIED, NATIVE_REJECTED, NOBODY_ABLE = 12, 1, 6, 6
HOSTILE_ENTERED = f"[dedicated] hostile sector entered ({HOME[0]},{HOME[1]},0)"
DUCKING = re.compile(r"shot while ducking merc=(\d+) ducked=(\d) health=(-?\d+)")
HOSTILES = re.compile(r"\[co-op entry test\] hostiles ([a-z ]+): sector=(\d+),(\d+) total=(\d+) garrison=\d+/(\d+)/\d+[^;\n]*((?:; group [^;\n]*)*)")


def hostiles(text, when):
    """The last count the test host gave at that moment: (everybody, the garrison's soldiers, the groups), or None."""
    found = [match for match in HOSTILES.finditer(text) if match[1] == when and [int(match[2]), int(match[3])] == HOME]
    return (int(found[-1][4]), int(found[-1][5]), found[-1][6].count("; group ")) if found else None


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=120, help="for one step")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def scenario(leg, what, marker):
    """The test host does it, back on the map; returns once its line is there."""
    before = log_text(leg.server).count(marker)
    arrange(leg, what)
    deadline = time.monotonic() + leg.timeout
    while log_text(leg.server).count(marker) <= before:
        leg.guard()
        if time.monotonic() > deadline:
            raise SmokeFailure(f"the test host never did '{what}'")
        time.sleep(0.2)


def press_tactical(leg, player):
    """Stock's Tactical button under the map; returns the server's answer, as that client got it."""
    deadline = time.monotonic() + leg.timeout
    ready = wait_ui(leg.probes[player], deadline, leg.guard, lambda value: value["ready"] and value["enabled"] and
                    value["decision"] == 0 and value["selected"] != [0, 0] and not value["action_pending"])
    earlier = (ready["action_result"] or {}).get("request_id", 0)
    press_exit(leg.probes[player], leg.guard, deadline, "tactical")
    return wait_ui(leg.probes[player], deadline, leg.guard, lambda value: not value["action_pending"] and
                   value["action_result"] is not None and value["action_result"]["request_id"] > earlier)["action_result"]


def order(leg):
    """The squad's travel order to the next sector, plotted with the mouse; returns the server's answer."""
    deadline = time.monotonic() + leg.timeout
    ready = wait_ui(leg.probes[0], deadline, leg.guard, lambda value: value["ready"] and value["enabled"] and
                    value["decision"] == 0 and value["selected"] != [0, 0] and not value["action_pending"])
    _, _, done = send_travel(leg.probes[0], ready, HOME, NEXT, deadline, leg.guard)
    return done["action_result"]


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the own-sector probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-own-sector-"))
    print(f"Installed own-sector logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_enemies_in_the_squads_own_sector", "seeded_native_fixture": True,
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
        leg = TourLeg(server, clients, run, args.timeout_seconds, evidence)
        evidence["starter"] = leg.win_here()

        scenario(leg, "faint", "[co-op entry test] faint ")
        refused = evidence["nobody_able"] = press_tactical(leg, 1)
        if (refused["action"], refused["outcome"], refused["native_detail"]) != (ENTER_SECTOR, NATIVE_REJECTED, NOBODY_ABLE):
            raise SmokeFailure(f"an unconscious squad was not refused: {refused}")

        scenario(leg, "doctor", "[co-op entry test] doctor ")
        scenario(leg, "beset", "[co-op entry test] hostiles beset: ")
        evidence["beset"] = hostiles(log_text(server), "beset")
        if evidence["beset"] != (26, 6, 2):
            raise SmokeFailure(f"the test host put {evidence['beset']} in the sector")
        stuck = evidence["travel_among_enemies"] = order(leg)
        if stuck["outcome"] != NATIVE_REJECTED:
            raise SmokeFailure(f"stock lets nobody leave a sector with enemies: {stuck}")
        evidence["travel_box"] = answer_refusal(leg.probes[0], leg.guard, time.monotonic() + leg.timeout)
        counts = tactical_counts(server, clients)
        entered = evidence["entered"] = press_tactical(leg, 0)
        if (entered["action"], entered["outcome"]) != (ENTER_SECTOR, APPLIED):
            raise SmokeFailure(f"the squad may not fight in its own sector: {entered}")
        wait_for_marker(server, HOSTILE_ENTERED, args.timeout_seconds)
        wait_tactical(server, clients, counts, args.timeout_seconds)
        leg.probes = [_Probe(client) for client in clients]
        leg.settled()
        scenario(leg, "shot-ducking", "shot while ducking ")
        shot = evidence["shot_ducking"] = [int(value) for value in DUCKING.findall(log_text(server))[-1]]
        if shot[1:] != [1, 0]:
            raise SmokeFailure(f"the test host did not shoot a ducking merc dead: {shot}")
        leg.settled()
        leg.win_here()
        evidence["on_entry"] = hostiles(log_text(server), "on entry")
        evidence["after"] = hostiles(log_text(server), "after the seeded win")
        if evidence["after"] != (0, 0, 0):
            raise SmokeFailure(f"the dead still count in the won sector: {evidence['after']}")
        left = evidence["travel_after"] = order(leg)
        if left["outcome"] != APPLIED:
            raise SmokeFailure(f"the squad cannot leave the sector it won: {left}")
        squad = evidence["squad_after"] = [member["slot"] for group in query(leg.probes[0], "GROUPS", "groups",
                time.monotonic() + leg.timeout, leg.guard)["groups"] for member in group["members"]]
        if not squad or shot[0] in squad:
            raise SmokeFailure(f"merc {shot[0]} was shot dead and still travels along: {squad}")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["passed"] = True
        print("PASS: nobody enters a sector in which nobody can act; a squad among the enemy fights there, "
              "wins, and leaves without its dead; the server stopped with a clean checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed own-sector probe failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "own-sector-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
