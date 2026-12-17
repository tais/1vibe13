#!/usr/bin/env python3
"""Installed: every merc can be dismissed, so an ended contract never stops a campaign.

An ended contract holds the clock until the players extend it or let the merc go. Two
clients win the starter battle (seeded) and go back to the map. Then:

1. a player hires a merc on the laptop. The merc lands in quiet A9, where nobody ever
   stood on a tile of the map, and is dismissed at once: the server used to have no
   place for the gear and said no;
2. the test host lets every contract end shortly after the squad leaves for the next
   sector. One merc is dismissed on the road, which the server used to refuse although
   the squad could not arrive before the decision; the others are extended, and the
   squad arrives without the one.

Both times the gear must lie in A9, on a tile of the map. The server then stops with a
clean checkpoint. Nothing is painted.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

import full_engine_coop_installed_contracts as contracts
from full_engine_coop_installed_drassen_leg import A9, travel_leg
from full_engine_coop_installed_hiring import shared_context, wait_snapshot
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_sectors import arrange
from full_engine_coop_installed_tour import TourLeg, reinforce

ROOT = Path(__file__).resolve().parents[1]
NEXT = [9, 2]  # B9
MINUTES = 20   # no sector is that near on foot
COUNT = re.compile(r"\[co-op entry test\] (contracts|items|quits) (\d+),(\d+): found=(\d+) nowhere=(\d+)")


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


def counts(text, what):
    """Every count of this kind the test host gave: (how many, how many of them on no tile)."""
    return [(int(match[4]), int(match[5])) for match in COUNT.finditer(text) if match[1] == what]


def ask(leg, what, *numbers):
    """The test host does it on the map; returns its count."""
    before = len(counts(log_text(leg.server), what))
    arrange(leg, " ".join(map(str, (what, *numbers))))
    deadline = time.monotonic() + leg.timeout
    while len(found := counts(log_text(leg.server), what)) <= before:
        leg.guard()
        if time.monotonic() > deadline:
            raise SmokeFailure(f"the test host never did '{what}'")
        time.sleep(0.2)
    return found[-1]


def gear_problem(before, after):
    """What is wrong with the gear a dismissed merc left in A9 (empty when it holds)."""
    if after[0] <= before[0]:
        return f"no gear was left behind in A9: {before} -> {after}"
    if after[1] > before[1]:
        return f"gear was left on no tile of the map: {before} -> {after}"
    return ""


def dismiss(leg, actor):
    """Stock's contract menu: Dismiss, then YES. The merc leaves both rosters and the gear stays in A9."""
    before = ask(leg, "items", *A9)
    record = contracts.decide_measured(leg.probes, leg.guard, leg.timeout, contracts.DISMISS, actor)
    if record["receipt"]["outcome"] != contracts.APPLIED:
        raise SmokeFailure(f"merc {actor} cannot be dismissed: {record['receipt']}")
    wait_snapshot(leg.probes, leg.guard, leg.timeout, lambda s: shared_context(s) and
                  all(contracts.roster_row(economy, actor) is None for economy in s["economy"]), leg.evidence)
    record["items"] = [before, ask(leg, "items", *A9)]
    if problem := gear_problem(*record["items"]):
        raise SmokeFailure(problem)
    return record


class RoadLeg(TourLeg):
    """The first merc whose contract ends on the road is dismissed there."""

    def decide_contracts(self):
        if "on_the_road" not in self.evidence:
            actor = contracts.next_due(self.probes[0], self.guard, self.timeout)
            economy = contracts.paired_query(self.probes, "ECONOMY", "economy", time.monotonic() + self.timeout, self.guard)[0]
            row = contracts.roster_row(economy, actor) if actor else None
            if row is None or not row["between"] or row["sector"] != A9 + [0]:
                raise SmokeFailure(f"the contract did not end on the road out of A9: {row}")
            self.evidence["on_the_road"] = dict(dismiss(self, actor), row=row)
            print(f"Merc {actor} was dismissed on the road.", flush=True)
            return True
        return super().decide_contracts()


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the road-contract probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-road-contract-"))
    print(f"Installed road-contract logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_victories_contract_ends_on_the_road", "seeded_native_fixture": True,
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
        leg = RoadLeg(server, clients, run, args.timeout_seconds, evidence)
        evidence["starter"] = leg.win_here()

        reinforce(leg, 1)
        hired = evidence["hires"][0]["actor"]
        evidence["never_stood"] = dismiss(leg, hired)
        print(f"Merc {hired} landed in quiet A9 and was dismissed there.", flush=True)

        evidence["ending"] = ask(leg, "contracts", MINUTES, 0)
        travel_leg(leg, args.timeout_seconds * 4, A9, NEXT, must_fight=False)
        if "on_the_road" not in evidence:
            raise SmokeFailure("no contract ended on the road")
        rows = evidence["arrived"] = wait_snapshot(leg.probes, leg.guard, leg.timeout, shared_context, evidence)["economy"][0]["roster"]
        if len(rows) != evidence["ending"][0] - 1 or any(row["sector"] != NEXT + [0] or row["between"] for row in rows):
            raise SmokeFailure(f"the squad did not arrive without the one merc: {evidence['ending']} {rows}")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["passed"] = True
        print("PASS: a merc who never stood on the map and one on the road were dismissed, their gear lies in A9, "
              f"{len(rows)} merc(s) travelled on, and the server stopped with a clean checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed road-contract probe failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "road-contract-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
