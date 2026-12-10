#!/usr/bin/env python3
"""Installed Omerta -> Drassen leg (9.1): the campaign's first real trip.

Two clients win the starter battle at A9 (seeded) and return to the map. Then,
through stock Screen input only, one player orders the squad to Drassen's
airport (D13: three sectors south and four east, with the map's arrow keys and
Enter) and the time leader runs the clock. No fixture moves the squad or clears
its route. Every battle on the way, and the airport's own garrison, is entered
from its arrival decision and won (a seeded victory, as the starter battle is);
after each win the squad returns to the map, which saves the campaign, and the
route is ordered again. Meanwhile scenes are skipped and campaign notices
acknowledged as players would. The leg ends with the airport taken, the squad
on the map at D13, and the server stopping with a clean checkpoint. Seeded
victories only; queued Screen input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_battle_notice import scope as notice_scope, validate as validate_notice
from full_engine_coop_installed_campaign import (
    group_with_id, paired_query, press_battle, qualification_guard, require_applied, scoped_input, wait_shared, wait_ui,
)
from full_engine_coop_installed_contracts import press_run, skip_scene
from full_engine_coop_installed_exit_grid import seed_victory, tactical_counts, wait_count, wait_tactical
from full_engine_coop_installed_militia_battle import acknowledge
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_turns import _coherent, _unlocked
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
KEY_NORTH, KEY_SOUTH, KEY_WEST, KEY_EAST, KEY_ENTER = 3, 4, 5, 6, 7
TRAVEL = 1
BATTLE_DECISION = 3
STRATEGIC, TACTICAL = 2, 3
A9, D13 = [9, 1], [13, 4]
IDLE_SECONDS = 3600  # game seconds a travelling squad may sit in one sector


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--leg-seconds", type=float, default=1800)
    parser.add_argument("--trust-route", action="store_true",
                        help="negative control: do not order the squad again after a battle")
    parser.add_argument("--client-resolution", type=int,
                        help="evidence only: the clients' SCREEN_RESOLUTION (Ja2/local.h ids, e.g. 0 640x480)")
    parser.add_argument("--decision-screenshot", action="store_true",
                        help="evidence only: both clients screenshot the first battle decision before it is entered")
    args = parser.parse_args(argv)
    if args.client_resolution is not None and not 0 <= args.client_resolution <= 30:
        parser.error("client resolution must be a Ja2/local.h resolution id")
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if not 60 <= args.leg_seconds <= 7200:
        parser.error("the leg's budget must be 60..7200 seconds")
    return args


def next_key(destination, target, squad):
    """The stock map key that moves the destination cursor one sector toward
    `target` ([0, 0] is no cursor yet: it starts on the squad's sector)."""
    if destination == [0, 0]:
        destination = squad
    if destination == target:
        return None
    x, y = destination
    if y != target[1]:
        return KEY_SOUTH if y < target[1] else KEY_NORTH
    return KEY_EAST if x < target[0] else KEY_WEST


def order_route(probe, guard, timeout, target, squad):
    """One player's stock map order: the arrow keys move the destination to
    `target`, Enter sends the squad. Returns (group identity, receipt)."""
    deadline = time.monotonic() + timeout
    ui = wait_ui(probe, deadline, guard, lambda value: value["ready"] and value["enabled"] and
                 value["selected"] != [0, 0] and not value["action_pending"] and value["decision"] == 0)
    identity = ui["selected"]
    for _ in range(32):
        key = next_key(ui["destination"], target, squad)
        if key is None:
            break
        before = ui["destination"]
        scoped_input(probe, ui, key, deadline, guard)
        ui = wait_ui(probe, deadline, guard, lambda value: value["ready"] and value["destination"] != before)
    else:
        raise SmokeFailure(f"the destination cursor never reached {target}: {ui['destination']}")
    earlier = (ui["action_result"] or {}).get("request_id", 0)
    scoped_input(probe, ui, KEY_ENTER, deadline, guard)
    done = wait_ui(probe, deadline, guard, lambda value: not value["action_pending"] and
                   value["action_result"] is not None and value["action_result"]["request_id"] > earlier)
    require_applied(done["action_result"], ui, TRAVEL, identity, target)
    return identity, done["action_result"]


class Leg:
    """The shared run state: fresh probes and guard after each map return."""

    def __init__(self, server, clients, run, timeout, evidence):
        self.server, self.clients, self.run, self.timeout, self.evidence = server, clients, run, timeout, evidence
        self.checkpoints = 0  # committed map-return saves (CHECKPOINT_MARKER lines)
        self.planned = 0      # reconnects each client has had on purpose
        self.sequence = 0     # seeded victory triggers
        self.probes = [_Probe(client) for client in clients]
        self.guard = qualification_guard(server, clients)

    def adopt(self, probes, planned):
        """Go on from where another leg left the campaign (the campaign driver)."""
        self.probes, self.planned = probes, planned
        self.guard = qualification_guard(self.server, self.clients, planned_reconnects=planned)
        self.checkpoints = log_text(self.server).count(CHECKPOINT_MARKER)
        self.sequence = len(list((self.run / "server").glob("controlled-battle-trigger.request.*")))

    def readmit(self):
        self.guard = qualification_guard(self.server, self.clients, planned_reconnects=self.planned)
        self.probes = [_Probe(client) for client in self.clients]

    def settled(self):
        """Both clients at the same idle player boundary of the loaded battle on
        two reads a second apart: no interrupt, the players' turn if in combat,
        nothing outstanding. The fixture refuses (and stops) a victory seeded
        at any other moment, as on entering a town where the enemy moves first."""
        deadline = time.monotonic() + self.timeout
        last = None
        while time.monotonic() < deadline:
            states = _states(self.probes, deadline, self.guard)
            idle = (states[0]["world"] == states[1]["world"] and _coherent(states) and _unlocked(states) and
                    all(value["ready"] and not value["resynchronizing"] and value["interrupt_phase"] == 0 and
                        (not value["in_combat"] or value["team"] == 0) for value in states))
            key = (states[0]["world"], states[0]["turn_serial"], states[1]["turn_serial"]) if idle else None
            if key is not None and key == last:
                return states
            last = key
            time.sleep(1.0)
        raise SmokeFailure("the battle never settled at an idle player boundary")

    def win_here(self):
        """Seed the victory in the loaded battle, then return to the map once the sector is secured."""
        previous = max(_secured_marker_sectors(self.server), default=0)
        self.sequence += 1
        seed_victory(self.run / "server", self.settled(), self.sequence)
        returned = return_from_secured_sector(self.probes, self.guard, self.server, self.timeout, previous=previous)
        self.checkpoints += 1
        self.planned += 1
        wait_count(self.server, CHECKPOINT_MARKER, self.checkpoints, self.timeout)
        self.readmit()
        return returned

    def enter_battle(self, arrival, follower):
        """Any player enters the battle from its arrival decision (stock's pre-battle panel's Go to Sector button)."""
        counts = tactical_counts(self.server, self.clients)
        deadline = time.monotonic() + self.timeout
        entry = wait_ui(self.probes[follower], deadline, self.guard, lambda value: value["ready"] and
                        value["enabled"] and value["decision"] == arrival["decision"])
        press_battle(self.probes[follower], entry, "go_to_sector", deadline, self.guard)
        wait_tactical(self.server, self.clients, counts, self.timeout)
        self.probes = [_Probe(client) for client in self.clients]


def capture_decision(leg, arrival):
    """Evidence only: both clients' screens while the battle decision waits on the map."""
    from full_engine_coop_installed_map_travel import screenshot  # the map probes import this module
    deadline = time.monotonic() + leg.timeout
    for probe in leg.probes:
        wait_ui(probe, deadline, leg.guard, lambda value: value["ready"] and value["enabled"] and
                value["decision"] == arrival["decision"])
    for probe in leg.probes:
        screenshot(probe, leg.guard, deadline)
    leg.evidence["decision_screenshots"] = [str(client.log_path.parent / "Screenshots" / "SCREEN00000.png")
                                            for client in leg.clients]


def drassen_leg(leg, budget, trust_route=False, capture=False):
    """From the map after the A9 victory to Drassen's airport, taken and saved."""
    evidence = leg.evidence
    battles = evidence.setdefault("battles", [])
    visits = evidence.setdefault("visits", [])
    orders = evidence.setdefault("route_orders", [])
    identity, ordered, last_time, idle = None, False, 0, None
    deadline = time.monotonic() + budget
    while time.monotonic() < deadline:
        snapshot = wait_shared(leg.probes, leg.guard, leg.timeout,
                               lambda value: value["campaign"][0]["phase"] == STRATEGIC)
        campaign = snapshot["campaign"][0]
        leader = next(index for index, value in enumerate(snapshot["campaign"]) if value["local_leader"])
        follower = 1 - leader
        arrival = campaign["arrival"]
        if arrival["decision"]:
            sector = [arrival["x"], arrival["y"], arrival["z"]]
            if arrival["kind"] != BATTLE_DECISION:
                raise SmokeFailure(f"the route met an arrival decision the leg does not take: {arrival}")
            print(f"Battle at {sector} on the way to Drassen; entering it.", flush=True)
            if capture and "decision_screenshots" not in evidence:
                capture_decision(leg, arrival)
            leg.enter_battle(arrival, follower)
            returned = leg.win_here()
            battles.append({"sector": sector, "secured": returned.get("secured_sector")
                            if isinstance(returned, dict) else None, "world_seconds": campaign["world_seconds"]})
            # Stock clears the route of every group that enters the battle
            # (PreBattle Interface.cpp, ClearMovementForAllInvolvedPlayerGroups):
            # after a win the player orders the squad on again.
            ordered = trust_route
            continue
        if identity is not None:
            group = group_with_id(snapshot, identity)
            here = [group["x"], group["y"]]
            if not visits or visits[-1] != here:
                visits.append(here)
            if here == D13 and not group["between"]:
                if not any(battle["sector"] == D13 + [0] for battle in battles):
                    raise SmokeFailure("the squad reached D13 without the airport's battle")
                evidence["arrived_world_seconds"] = campaign["world_seconds"]
                return
            # A squad on its way never sits in a sector for an hour of running
            # time: that would be a route lost without a battle.
            if group["between"] or idle is None or idle[0] != here:
                idle = (here, campaign["world_seconds"])
            elif ordered and campaign["world_seconds"] - idle[1] > IDLE_SECONDS:
                raise SmokeFailure(f"the squad sat in {here} for an hour of running time: its route to D13 was lost")
        if skip_scene(leg.probes, leg.guard, 60, evidence):
            continue
        views = paired_query(leg.probes, "BATTLE_NOTICE_UI", "battle_notice_ui", time.monotonic() + 60, leg.guard)
        if all(validate_notice(view) for view in views) and notice_scope(views[0]) == notice_scope(views[1]):
            acknowledge(leg.probes, leg.guard, views, 0, 60, evidence)
            evidence.setdefault("notices_acknowledged", []).append(views[0].get("notice"))
            continue
        if not ordered:
            squad = visits[-1] if visits else A9
            identity, receipt = order_route(leg.probes[follower], leg.guard, leg.timeout, D13, squad)
            orders.append({"from": squad, "receipt": receipt})
            ordered = True
            continue
        if not campaign["compression_active"]:
            last_time = press_run(leg.probes[leader], leg.guard, last_time, evidence)
        time.sleep(1.0)
    raise SmokeFailure(f"the squad did not take Drassen's airport within {budget:.0f} s "
                       f"(visits {visits}, battles {[battle['sector'] for battle in battles]})")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("Drassen leg probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-drassen-leg-"))
    print(f"Installed Drassen leg logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
        if name != "server" and args.client_resolution is not None:
            from full_engine_coop_installed_map_travel import set_resolution  # see capture_decision
            set_resolution(run / name / ja2_ini.name, args.client_resolution)
    evidence = {"qualification_scope": "seeded_victories_real_route_omerta_to_drassen", "seeded_native_fixture": True,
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
        evidence["starter"] = leg.win_here()
        drassen_leg(leg, args.leg_seconds, args.trust_route, args.decision_screenshot)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        print(f"PASS: the squad travelled A9 -> D13 on one stock map order per stretch "
              f"(visits {evidence['visits']}); it won {len(evidence['battles'])} battle(s) on the way "
              f"({[battle['sector'] for battle in evidence['battles']]}), took Drassen's airport, and the server "
              f"stopped with a clean checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed Drassen leg failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "drassen-leg-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
