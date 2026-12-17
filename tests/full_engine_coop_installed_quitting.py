#!/usr/bin/env python3
"""Installed: a merc who goes home without being asked never stops the campaign.

Stock lets some people leave by themselves: a local recruit who has had no pay for three
days quits at midnight, and one who can't stand a colleague any longer quits within the
hour. The second kind opens a box that asks where the gear should stay.

Two clients win the starter battle (seeded) and go back to the map. The test host then
makes one merc after the other such a person; the players only run the clock. Each time
the merc must leave both rosters and the clock must run on for hours. Of the one who
leaves over a colleague the gear must lie in A9, on a tile of the map (stock takes the
gear of an unpaid recruit along). The server then stops with a clean checkpoint. Nothing
is painted.

With --in-sector the players have entered quiet A9 when the merc leaves: the merc must be
gone from the sector there too, and the players go back to the map afterwards.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

import full_engine_coop_installed_contracts as contracts
from full_engine_coop_installed_drassen_leg import A9, Leg, acknowledge_notice
from full_engine_coop_installed_hiring import shared_context, wait_snapshot
from full_engine_coop_installed_movement import _states
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_road_contract import ask, gear_problem
from full_engine_coop_installed_sectors import enter_quietly

ROOT = Path(__file__).resolve().parents[1]
UNPAID, UNPAID_OUT_COLD, HATES = 1, 2, 3
NAMES = {UNPAID: "an unpaid recruit", UNPAID_OUT_COLD: "an unpaid recruit who is out cold",
         HATES: "a merc who can't stand a colleague"}
WITHIN = {UNPAID: 26 * 3600, UNPAID_OUT_COLD: 26 * 3600, HATES: 3 * 3600}  # game seconds
RUNS_ON = 3 * 3600
DAY_TWO = 2 * 86400     # the campaign clock starts on day 1


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=120, help="for one step")
    parser.add_argument("--reasons", default="3,1,2", help="1 unpaid, 2 unpaid and out cold, 3 can't stand a colleague")
    parser.add_argument("--in-sector", action="store_true", help="they leave while the players stand in the sector")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    try:
        args.reasons = [int(reason) for reason in args.reasons.split(",")]
    except ValueError:
        parser.error("the reasons are numbers")
    if not 1 <= len(args.reasons) <= 3 or any(reason not in NAMES for reason in args.reasons):
        parser.error("one to three reasons, each 1, 2 or 3")
    return args


def run_until(leg, done, seconds, what):
    """The leader runs the clock until done(snapshot), at most that much game time."""
    deadline, began, last_time = time.monotonic() + leg.timeout * 3, None, 0
    while time.monotonic() < deadline:
        snapshot = wait_snapshot(leg.probes, leg.guard, leg.timeout, shared_context, leg.evidence)
        campaign = snapshot["campaign"][0]
        began = campaign["world_seconds"] if began is None else began
        if done(snapshot):
            return campaign["world_seconds"] - began
        if campaign["world_seconds"] - began > seconds:
            raise SmokeFailure(f"{what}: not within {seconds // 3600} hours")
        if campaign["arrival"]["decision"]:
            raise SmokeFailure(f"{what}: an arrival came first: {campaign['arrival']}")
        leader = next(index for index, value in enumerate(snapshot["campaign"]) if value["local_leader"])
        if (not contracts.skip_scene(leg.probes, leg.guard, 60, leg.evidence) and not acknowledge_notice(leg) and
                not campaign["compression_active"]):
            last_time = contracts.press_run(leg.probes[leader], leg.guard, last_time, leg.evidence)
        time.sleep(0.5)
    raise SmokeFailure(f"{what}: the clock stood still")


def leaves_the_sector(leg, reason):
    """In the loaded sector: the test host makes one merc leave in a minute. Returns their slot."""
    slot = ask(leg, "quits", reason, 1)[0]
    here = lambda state: any(actor["slot"] == slot and actor["team"] == 0 and actor["in_sector"] for actor in state["actors"])
    deadline = time.monotonic() + leg.timeout + 90
    if not all(here(state) for state in _states(leg.probes, deadline, leg.guard)):
        raise SmokeFailure(f"merc {slot} does not stand in the sector")
    while any(here(state) for state in _states(leg.probes, deadline, leg.guard)):
        if time.monotonic() > deadline:
            raise SmokeFailure(f"merc {slot} never left the sector")
        time.sleep(0.5)
    return slot


def quit_by_themselves(leg, reason, in_sector=False):
    """One merc leaves for that reason; returns what it took."""
    gear, left = ask(leg, "items", *A9), []
    if reason != HATES:     # stock pays nobody on the first day
        run_until(leg, lambda s: s["campaign"][0]["world_seconds"] >= DAY_TWO, 24 * 3600, "the second day")
    if in_sector:
        enter_quietly(leg, A9, lambda: left.append(leaves_the_sector(leg, reason)))
    # Out cold: pay day comes before the merc gets better.
    slot = left[0] if in_sector else ask(leg, "quits", reason, 5 if reason == UNPAID_OUT_COLD else 0)[0]
    def gone(snapshot):
        return all(all(row["actor"][0] != slot for row in economy["roster"]) for economy in snapshot["economy"])
    took = run_until(leg, gone, WITHIN[reason], f"{NAMES[reason]} leaves")
    began = wait_snapshot(leg.probes, leg.guard, leg.timeout, shared_context, leg.evidence)["campaign"][0]["world_seconds"]
    run_until(leg, lambda s: s["campaign"][0]["world_seconds"] >= began + RUNS_ON, 24 * 3600, "the clock runs on")
    record = {"reason": NAMES[reason], "slot": slot, "left_after": took, "gear": [gear, ask(leg, "items", *A9)]}
    if reason == HATES and (problem := gear_problem(*record["gear"])):
        raise SmokeFailure(problem)
    return record


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the quitting probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-quitting-"))
    print(f"Installed quitting logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_victory_mercs_leave_by_themselves", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False, "quit": []}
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
        evidence["starter"] = leg.win_here()
        for reason in args.reasons:
            evidence["quit"].append(quit_by_themselves(leg, reason, args.in_sector))
            print(f"{NAMES[reason]} left after {evidence['quit'][-1]['left_after'] / 3600:.1f} h; the clock ran on.", flush=True)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["passed"] = True
        print(f"PASS: {len(args.reasons)} merc(s) went home by themselves, the clock ran on each time, and the server "
              "stopped with a clean checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed quitting probe failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "quitting-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
