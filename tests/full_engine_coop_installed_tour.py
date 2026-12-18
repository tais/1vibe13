#!/usr/bin/env python3
"""Installed tour (9.2): one two-player campaign beyond Drassen, town by town.

After the trip to Drassen (full_engine_coop_installed_drassen_leg.py) the squad
goes on along --route: by default the SAM site at D15, Alma, the SAM site at I8,
Cambria, Estoni, San Mona, the SAM site at D2, Chitzena, Grumm, Orta, Balime and
the first streets of Meduna. Each stretch is one order on stock's map. Battles
are entered from their decision and won (seeded, or by fighting with
--fight-battles N, after --seeded-first N seeded ones), scenes are skipped, notices
acknowledged, and a contract that ends is renewed by a week (by a day, or the merc
dismissed, when the money or the merc says no). With --hire N a player hires N mercs from AIM after the first battle,
and the trip waits until they have joined the squad. With --doctor the test host treats the wounded after every battle,
so that four mercs last for the whole route. A stop that asks for something else
fails by name: that is what this probe looks for. Queued Screen input, not
physical OS input or pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

import full_engine_coop_installed_contracts as contracts
from full_engine_coop_installed_drassen_leg import (
    A9, D13, NOTICE_DECISION, STRATEGIC, Leg, acknowledge_notice, drassen_leg, pass_notice, travel_leg,
)
from full_engine_coop_installed_hiring import wait_snapshot
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
DOCTOR = re.compile(r"\[co-op entry test\] doctor \d+: treated=(\d+)")
PEOPLE = re.compile(r"\[co-op entry test\] people slots=(\d+) (?:held=(\d+) )?named=(\d+) ")
GAPS = 12                               # slots a sector may leave empty between its people (older hosts)
SLOT_LIMIT = 200                        # an 8-bit loop over the slots never ends at 256
ROUTE = ("D15 H13 H14 I14 I13 I8 G9 G8 F8 F9 I6 D5 C5 C6 D2 B2 A2 G1 G2 H2 H1 H3 K4 L11 L12 N5 N4 N3")


def sector(name):
    """[column, row] of a sector such as D13."""
    found = re.fullmatch(r"([A-P])(1[0-6]|[1-9])", name)
    if not found:
        raise ValueError(f"not a sector: {name}")
    return [int(found.group(2)), ord(found.group(1)) - ord("A") + 1]


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--leg-seconds", type=float, default=1800, help="the budget of one stretch")
    parser.add_argument("--route", default=ROUTE, help="sectors to visit after Drassen, in order")
    parser.add_argument("--from-omerta", action="store_true", help="start the route at A9 instead of going to Drassen first")
    parser.add_argument("--doctor", action="store_true", help="the test host treats the wounded after every battle")
    parser.add_argument("--hire", type=int, default=0, help="AIM mercs to hire after the first battle (0..2: the squad holds six)")
    parser.add_argument("--fight-battles", type=int, default=0)
    parser.add_argument("--seeded-first", type=int, default=0, help="seeded wins before the battles to fight")
    parser.add_argument("--battle-seconds", type=float, default=3600)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if not 60 <= args.leg_seconds <= 7200:
        parser.error("a stretch's budget must be 60..7200 seconds")
    if not 0 <= args.seeded_first <= 40 or (args.seeded_first and not args.fight_battles):
        parser.error("0..40 seeded wins can come before battles to fight")
    if not 0 <= args.fight_battles <= 40 or not 60 <= args.battle_seconds <= 14400:
        parser.error("0..40 battles of 60..14400 seconds can be fought")
    if not 0 <= args.hire <= 2:
        parser.error("the squad has room for 0..2 more mercs")
    try:
        args.route = [sector(name) for name in args.route.split()]
    except ValueError as error:
        parser.error(str(error))
    return args


def slot_problem(log):
    """What the test host's lines about people say is wrong. Slots that stayed behind when people left made the server
    count for ever at the twelfth sector, a whole sector's people each time. The host says how many slots hold somebody
    now: each of them must name a living person. The highest slot ever used may lie well above that, as a sector's
    own loading takes some people away again (Cambria up to 13), but not near 256. Older hosts only told the highest
    slot: a sector may use as many as the fullest one so far had people, and a few more."""
    most = 0
    for slots, held, named in ((int(slots), held, int(named)) for slots, held, named in PEOPLE.findall(log)):
        most = max(most, named)
        if held and int(held) > named:
            return f"{int(held) - named} slot(s) are held by people who are gone: {held} held, {named} people"
        if held and slots > SLOT_LIMIT:
            return f"a sector with {named} people reaches slot {slots}"
        if not held and slots > most + GAPS:
            return f"a sector with {named} people uses {slots} slots; the fullest one so far had {most} people"
    return "" if most else "the test host reported no people"


def renewal(member, balance):
    """The longest renewal up to a week the money allows, or a dismissal."""
    return next((choice for choice, price in ((contracts.ONE_WEEK, member["salary"][1]), (contracts.ONE_DAY, member["salary"][0]))
                 if price <= balance), contracts.DISMISS)


class TourLeg(Leg):
    """A leg on which contracts end, and on which a doctor may treat the wounded."""

    doctor = False
    seeded_first = 0

    def win_here(self):
        waiting = 0
        if self.seeded_first:
            self.seeded_first -= 1
            waiting, self.to_fight = self.to_fight, 0
        returned = super().win_here()
        self.to_fight += waiting
        if self.doctor:
            # Back on the map; another arrival may come first, and then the doctor waits for it.
            from full_engine_coop_installed_sectors import arrange  # it imports this module
            arrange(self, "doctor")
        return returned

    def decide_contracts(self):
        """Every ended contract, through stock's contract menu. True when there was one."""
        refused = set()
        decided = False
        while (actor := contracts.next_due(self.probes[0], self.guard, self.timeout)) is not None:
            balance = contracts.settled_balance(self.probes, self.guard, self.timeout)
            team = contracts.listed_row(self.probes[0], self.guard, contracts.time.monotonic() + self.timeout, actor,
                                        f"merc {actor} in the list")[0]["team"]
            choice = contracts.DISMISS if tuple(actor) in refused else renewal(contracts.member_of(team, actor), balance)
            record = contracts.decide_measured(self.probes, self.guard, self.timeout, choice, actor)
            outcome = record["receipt"]["outcome"]
            self.evidence.setdefault("contracts", []).append(
                {"actor": actor, "choice": choice, "outcome": outcome, "change": record["change"]})
            if outcome != contracts.APPLIED:
                if choice == contracts.DISMISS:
                    raise SmokeFailure(f"merc {actor} can be neither renewed nor dismissed: {record['receipt']}")
                refused.add(tuple(actor))
            decided = True
        return decided


def reinforce(leg, wanted):
    """The second player hires the mercs on the laptop; the clock runs until they have landed and joined the squad."""
    from full_engine_coop_installed_after_defeat import close_laptop, hire_squad, landed  # both import the leg's module
    steps = leg.evidence.setdefault("laptop", [])
    receipts = leg.evidence["hires"] = hire_squad(leg, 1, wanted, steps)
    close_laptop(leg, 1, steps)
    actors, deadline, last_time = [receipt["actor"] for receipt in receipts], time.monotonic() + leg.timeout * 3, 0
    while time.monotonic() < deadline:
        snapshot = wait_snapshot(leg.probes, leg.guard, leg.timeout, lambda s: s["campaign"][0]["phase"] == STRATEGIC, leg.evidence)
        campaign = snapshot["campaign"][0]
        leader = next(index for index, value in enumerate(snapshot["campaign"]) if value["local_leader"])
        rows = landed(snapshot["economy"][0], actors)
        if campaign["arrival"]["decision"]:
            if campaign["arrival"]["kind"] == NOTICE_DECISION:
                pass_notice(leg, campaign["arrival"], 1 - leader)
            else:
                leg.enter_battle(campaign["arrival"], 1 - leader)
                leg.win_here()
        elif len(rows) == len(actors):
            squads = [group for group in snapshot["groups"][0]["groups"] if [group["x"], group["y"]] == A9]
            if len(squads) != 1 or any(row["group"] != [squads[0]["slot"], squads[0]["inc"]] for row in rows):
                raise SmokeFailure(f"the hired mercs did not join the squad in A9: {rows} {squads}")
            print(f"{len(rows)} hired merc(s) joined the squad after {campaign['world_seconds'] / 86400:.1f} days.", flush=True)
            return
        elif not contracts.skip_scene(leg.probes, leg.guard, 60, leg.evidence) and not acknowledge_notice(leg) and not campaign["compression_active"]:
            last_time = contracts.press_run(leg.probes[leader], leg.guard, last_time, leg.evidence)
        time.sleep(0.5)
    raise SmokeFailure("the hired mercs never landed")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the tour requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-tour-"))
    print(f"Installed tour logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_victories_tour_of_the_towns", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False, "reached": []}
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
        leg.to_fight, leg.battle_seconds, leg.doctor = args.fight_battles, args.battle_seconds, args.doctor
        leg.seeded_first = args.seeded_first
        evidence["starter"] = leg.win_here()
        here = A9
        if args.hire:
            reinforce(leg, args.hire)
        if not args.from_omerta:
            drassen_leg(leg, args.leg_seconds)
            here = D13
        for goal in args.route:
            evidence["under_way_to"] = goal
            travel_leg(leg, args.leg_seconds, here, goal, must_fight=False)
            here = goal
            evidence["reached"].append({"sector": goal, "world_hours": evidence["arrived_world_seconds"] // 3600})
            print(f"Reached {goal} after {evidence['arrived_world_seconds'] / 86400:.1f} days.", flush=True)
            problem = slot_problem(log_text(server))
            if problem:
                raise SmokeFailure(problem)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["treated"] = [int(count) for count in DOCTOR.findall(log_text(server))]
        evidence["passed"] = True
        print(f"PASS: the squad visited {len(args.route)} more sectors in {evidence['arrived_world_seconds'] / 86400:.1f} days, "
              f"won {len(evidence['battles'])} battle(s) on the way, decided {len(evidence.get('contracts', []))} contract(s), and "
              f"the server stopped with a clean checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed tour failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "tour-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
