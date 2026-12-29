#!/usr/bin/env python3
"""Installed Omerta -> Drassen leg (9.1): the campaign's first real trip.

Two clients win the starter battle at A9 (seeded) and return to the map. Then,
through stock Screen input only, one player orders the squad to Drassen's
airport (D13, with stock's mouse plot: a click on the squad's sector, then two
on D13) and the time leader runs the clock. No fixture moves the squad or clears
its route. Every battle on the way, and the airport's own garrison, is entered
from its arrival decision and won (a seeded victory, as the starter battle is);
after each win the squad returns to the map, which saves the campaign, and the
route is ordered again. Meanwhile scenes are skipped and campaign notices
acknowledged as players would. The leg ends with the airport taken, the squad
on the map at D13, and the server stopping with a clean checkpoint. Queued
Screen input, not physical OS input or painted pixels.

With --fight-battles N the players fight the first N battles themselves (see
full_engine_coop_installed_fought_battle.py) and bandage their mercs afterwards
with stock's Alt+A; the later ones are seeded. A merc the battle left too badly
hurt to travel stays behind as a patient, as stock's box asks of the players.

With --counterattack the squad then takes Drassen's other two sectors. Stock
answers with the queen's scene, which a player skips, and an attack on the
airport by four groups; the squad goes back there and beats it.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_battle_notice import scope as notice_scope, validate as validate_notice
from full_engine_coop_installed_battle_windows import finish_autoresolve, place_squads
from full_engine_coop_installed_campaign import (
    answer_notice, group_with_id, paired_query, press_battle, qualification_guard, wait_shared, wait_ui,
)
from full_engine_coop_installed_contracts import press_run, skip_scene
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_exit_grid import (
    fight_goes_on, second_wave, seed_victory, tactical_counts, wait_count, wait_players_turn, wait_tactical,
)
from full_engine_coop_installed_fought_battle import Fight
from full_engine_coop_installed_militia_battle import acknowledge
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _input, _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_turns import _coherent, _unlocked
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
TOO_LATE = "[co-op entry test] seeded win came too late"
SEEDED = "[co-op controlled battle] seeded outcome=starter-victory"
TRAVEL = 1
NOTICE_DECISION, BATTLE_DECISION = 1, 3
STRATEGIC, TACTICAL = 2, 3
A9, B13, C13, D13 = [9, 1], [13, 2], [13, 3], [13, 4]
IDLE_SECONDS = 3600  # game seconds a travelling squad may sit in one sector
ATTACK_WITHIN_SECONDS = 5 * 24 * 3600   # game seconds after Drassen's fall for the queen's attack to come
QUIET_SECONDS = 24 * 3600               # game seconds without another attack that count as having held


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--leg-seconds", type=float, default=1800)
    parser.add_argument("--trust-route", action="store_true",
                        help="negative control: do not order the squad again after a battle")
    parser.add_argument("--fight-battles", type=int, default=0,
                        help="how many battles, from the first on, the players fight themselves")
    parser.add_argument("--counterattack", action="store_true",
                        help="also take C13 and B13, and hold the airport against the queen's answer")
    parser.add_argument("--battle-seconds", type=float, default=3600, help="the budget of one fought battle")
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
    if not 0 <= args.fight_battles <= 20 or not 60 <= args.battle_seconds <= 14400:
        parser.error("0..20 battles of 60..14400 seconds can be fought")
    return args


class Leg:
    """The shared run state: fresh probes and guard after each map return."""

    def __init__(self, server, clients, run, timeout, evidence):
        self.server, self.clients, self.run, self.timeout, self.evidence = server, clients, run, timeout, evidence
        self.checkpoints = 0  # committed map-return saves (CHECKPOINT_MARKER lines)
        self.planned = 0      # reconnects each client has had on purpose
        self.sequence = 0     # seeded victory triggers
        self.to_fight = 0     # battles the players still fight themselves
        self.battle_seconds = 3600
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
        at any other moment, as on entering a town where the enemy moves first.
        Interrupts the players get in that turn are passed."""
        deadline = time.monotonic() + self.timeout
        last = None
        while time.monotonic() < deadline:
            states = wait_players_turn(self.probes, self.guard, self.timeout, self.evidence)
            idle = (states[0]["world"] == states[1]["world"] and _coherent(states) and _unlocked(states) and
                    all(value["ready"] and not value["resynchronizing"] and value["interrupt_phase"] == 0 and
                        (not value["in_combat"] or value["team"] == 0) for value in states))
            key = (states[0]["world"], states[0]["turn_serial"], states[1]["turn_serial"]) if idle else None
            if key is not None and key == last:
                return states
            last = key
            time.sleep(1.0)
        raise SmokeFailure("the battle never settled at an idle player boundary")

    def win_here(self, meanwhile=None):
        """Win the loaded battle, by fighting or seeded, then return to the map once the sector is secured.
        `meanwhile` is what happens in the won sector before."""
        previous = max(_secured_marker_sectors(self.server), default=0)
        if self.to_fight > 0:
            self.to_fight -= 1
            self.fight_here()
        else:
            self.win_every_wave(previous)
            # Whoever was hit before that bleeds to death on the road, as in stock.
            ended = self.bandage()
            if ended != "nobody bleeds":
                self.evidence.setdefault("bandaged", []).append(ended)
        if meanwhile:
            meanwhile()
        returned = return_from_secured_sector(self.probes, self.guard, self.server, self.timeout, previous=previous)
        self.checkpoints += 1
        self.planned += 1
        wait_count(self.server, CHECKPOINT_MARKER, self.checkpoints, self.timeout)
        self.readmit()
        return returned

    def win_every_wave(self, previous):
        """Seeded wins until the sector is the players', after the last secured one, `previous`. When the
        last enemy falls and the army knows of the mercs, more may come from next door: won the same way.
        They come in a later turn, or at once when the sector could not hold them all."""
        won, late, wins, since = None, 0, 0, None
        secured = lambda: max(_secured_marker_sectors(self.server), default=0) > previous
        deadline = time.monotonic() + self.timeout
        while not secured():
            self.guard()
            if won is not None and log_text(self.server).count(TOO_LATE) > late:
                won = None  # the turn changed under the trigger, as by an interrupt: ask again
                self.evidence["seeded_wins"] -= 1
            states = [] if won is None else _states(self.probes, deadline, self.guard)
            if won is None or log_text(self.server).count(SEEDED) <= wins or not fight_goes_on(states):
                since = None
            elif since is None:
                since = time.monotonic()
            at_once = since is not None and time.monotonic() - since > 3
            if won is None or (second_wave(states, won["turn_serial"]) or at_once) and not secured():
                self.sequence += 1
                states = self.settled()
                late, wins, since = log_text(self.server).count(TOO_LATE), log_text(self.server).count(SEEDED), None
                won = seed_victory(self.run / "server", states, self.sequence)
                self.evidence["seeded_wins"] = self.evidence.get("seeded_wins", 0) + 1
                deadline = time.monotonic() + self.timeout
            elif time.monotonic() > deadline:
                raise SmokeFailure("the won battle never left the players in a secured sector")
            time.sleep(0.2)

    def fight_here(self):
        """The two players win the loaded battle by fighting, and bandage whoever bleeds."""
        record = {}
        self.evidence.setdefault("fights", []).append(record)
        started = time.monotonic()
        Fight(self.probes, self.guard, self.server, self.battle_seconds, record).run()
        record["seconds"] = round(time.monotonic() - started)
        self.probes = [_Probe(client) for client in self.clients]
        if record["outcome"] != "won":
            raise SmokeFailure(f"the players {record['outcome']} a battle: {json.dumps(record)}")
        print(f"Won by fighting: {record['enemies_down']} enemies down in {record['turns']} turns, "
              f"{len(record['mercs_down'])} merc(s) down.", flush=True)
        record["bandaged"] = self.bandage()

    def bandage(self):
        """Stock's Alt+A in the won sector: how it ended, or why the server refused it."""
        from full_engine_coop_installed_auto_bandage import (  # it imports this module through the map probes
            AUTO_BANDAGE, ENTER, ask, campaign_ui, sessions, wait_ui as wait_sector_ui,
        )
        from full_engine_coop_installed_map_time import middle
        deadline = time.monotonic() + self.timeout
        states = _states(self.probes, deadline, self.guard)
        mercs = {tuple(merc) for state in states for merc in state["assigned"]}
        if not any(actor["bleeding"] for actor in states[0]["actors"] if (actor["slot"], actor["inc"]) in mercs):
            return "nobody bleeds"
        before = len(sessions(log_text(self.server))[1])
        _input(self.probes[0], ask(self.probes[0], self.guard, deadline), ENTER, deadline, self.guard)
        while time.monotonic() < deadline:
            ends = sessions(log_text(self.server))[1]
            if len(ends) > before:
                return ends[before][0]
            result = campaign_ui(self.probes[0], self.guard, deadline).get("action_result")
            if result and result["action"] == AUTO_BANDAGE and result["native_detail"]:
                refusal = wait_sector_ui(self.probes[0], self.guard, deadline, lambda value: value["box"]["shown"],
                                         "stock's refusal box")["box"]
                click(self.probes[0], self.guard, deadline, *middle(refusal["button"]), "LEFT")
                return refusal["text"]
            time.sleep(0.1)
        raise SmokeFailure("auto-bandage neither ran nor was refused")

    def decide_contracts(self):
        """The trip to Drassen is over before the first contract ends; a longer one overrides this."""
        raise SmokeFailure("a contract ended on the way")

    def enter_battle(self, arrival, follower):
        """Any player enters the battle from its arrival decision (stock's pre-battle panel's Go to Sector button)."""
        counts = tactical_counts(self.server, self.clients)
        deadline = time.monotonic() + self.timeout
        entry = wait_ui(self.probes[follower], deadline, self.guard, lambda value: value["ready"] and
                        value["enabled"] and value["decision"] == arrival["decision"])
        press_battle(self.probes[follower], entry, "go_to_sector", deadline, self.guard)
        if arrival["native_placement"]:
            self.evidence.setdefault("placements", []).append(place_squads(self.probes, self.guard, self.timeout))
        wait_tactical(self.server, self.clients, counts, self.timeout)
        self.probes = [_Probe(client) for client in self.clients]


def pass_notice(leg, arrival, follower):
    """Stock's "Squad 1 has noticed someone in sector ..." box: Continue on the way, OK where the route ends."""
    label = f"{'ABCDEFGHIJKLMNOP'[arrival['y'] - 1]}{arrival['x']}"
    deadline = time.monotonic() + leg.timeout
    ui = wait_ui(leg.probes[follower], deadline, leg.guard, lambda value: value["ready"] and value["enabled"] and
                 value["decision"] == arrival["decision"] and not value["action_pending"])
    answer_notice(leg.probes[follower], ui, "button", label, arrival["final_destination"], deadline, leg.guard)
    wait_shared(leg.probes, leg.guard, leg.timeout,
                lambda value: value["campaign"][0]["arrival"]["decision"] != arrival["decision"])
    leg.evidence.setdefault("notices", []).append(label)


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
    travel_leg(leg, budget, A9, D13, trust_route=trust_route, capture=capture)


def counterattack_leg(leg, budget):
    """From the taken airport: the rest of Drassen, the queen's scene, and her attack on the airport beaten."""
    here = D13
    for sector in (C13, B13):
        # The road from Omerta may have led through them already.
        if not any(battle["sector"] == sector + [0] for battle in leg.evidence["battles"]):
            travel_leg(leg, budget, here, sector)
            here = sector
    if here != D13:
        travel_leg(leg, budget, here, D13, must_fight=False)
    hold_leg(leg, budget, D13)


def hold_leg(leg, budget, sector):
    """The squad waits in `sector`, running the clock, until it has beaten an attack there and a day has passed
    without another one."""
    evidence, deadline = leg.evidence, time.monotonic() + budget
    attacks = evidence.setdefault("attacks", [])
    began = quiet_since = None
    last_time = 0
    while time.monotonic() < deadline:
        snapshot = wait_shared(leg.probes, leg.guard, leg.timeout,
                               lambda value: value["campaign"][0]["phase"] == STRATEGIC)
        campaign = snapshot["campaign"][0]
        now = campaign["world_seconds"]
        began = now if began is None else began
        quiet_since = now if quiet_since is None else quiet_since
        leader = next(index for index, value in enumerate(snapshot["campaign"]) if value["local_leader"])
        arrival = campaign["arrival"]
        if arrival["decision"]:
            where = [arrival["x"], arrival["y"], arrival["z"]]
            if arrival["kind"] != BATTLE_DECISION or where != sector + [0]:
                raise SmokeFailure(f"unexpected decision while holding {sector}: {arrival}")
            print(f"Attack on {where} at {now // 3600} h; defending it.", flush=True)
            leg.enter_battle(arrival, 1 - leader)
            leg.win_here()
            attacks.append({"sector": where, "world_seconds": now})
            quiet_since = None
            continue
        if skip_scene(leg.probes, leg.guard, 60, evidence):
            continue
        if acknowledge_notice(leg):
            continue
        if attacks and now - quiet_since > QUIET_SECONDS:
            evidence["held_world_seconds"] = now
            return
        if now - began > ATTACK_WITHIN_SECONDS and not attacks:
            raise SmokeFailure(f"no attack on {sector} within {ATTACK_WITHIN_SECONDS // 3600} hours")
        if not campaign["compression_active"]:
            last_time = press_run(leg.probes[leader], leg.guard, last_time, evidence)
        time.sleep(1.0)
    raise SmokeFailure(f"{sector} was not held within {budget:.0f} s: attacks {attacks}")


def decide_ended_contracts(leg):
    """Stock's contract menu for every merc whose contract has ended: a week if the bank holds it, else a day,
    else the merc is dismissed; a merc whom stock lets go (WillMercRenew) is dismissed too. The decisions."""
    from full_engine_coop_installed_contracts import (
        APPLIED, DISMISS, MERC_REFUSES, NATIVE_REJECTED, ONE_DAY, ONE_WEEK, decide_measured, listed_row, member_of,
        next_due, ready_campaigns, settled_balance, shaded_lines,
    )
    decisions = []
    while ready_campaigns(leg.probes, leg.guard, time.monotonic() + leg.timeout)[0]["contracts_due"]:
        if len(decisions) > 12:
            raise SmokeFailure("contracts kept ending while being decided")
        actor = next_due(leg.probes[0], leg.guard, leg.timeout)
        if actor is None:
            raise SmokeFailure("the server holds the clock for ended contracts the roster does not show")
        value, _ = listed_row(leg.probes[0], leg.guard, time.monotonic() + leg.timeout, actor, f"merc {actor}")
        shaded = shaded_lines(member_of(value["team"], actor), settled_balance(leg.probes, leg.guard, leg.timeout))
        choice = next((line for line in (ONE_WEEK, ONE_DAY) if not shaded & (1 << line)), DISMISS)
        decision = decide_measured(leg.probes, leg.guard, leg.timeout, choice, actor)
        receipt = decision["receipt"]
        if receipt["outcome"] == NATIVE_REJECTED and receipt["native_detail"] == MERC_REFUSES and choice != DISMISS:
            time.sleep(1.0)
            decision = dict(decide_measured(leg.probes, leg.guard, leg.timeout, DISMISS, actor), after_refusal=True)
            receipt = decision["receipt"]
        if receipt["outcome"] != APPLIED:
            raise SmokeFailure(f"a contract decision was not applied: {receipt}")
        decisions.append({"actor": actor, "choice": decision["choice"], "change": decision["change"],
                          "after_refusal": decision.get("after_refusal", False)})
        time.sleep(1.0)
    return decisions


def soak_leg(leg, budget, days):
    """The clock runs `days` more game days and the players answer what comes, as players would: a battle is
    entered and won, a scene skipped, a battle notice acknowledged, ended contracts decided in stock's menu.
    Any other decision is a wall: the leg stops and says what it was."""
    evidence, deadline = leg.evidence.setdefault("soak", {"days": days}), time.monotonic() + budget
    for key in ("battles", "contracts", "scenes", "notices"):
        evidence.setdefault(key, [])
    began, last_time = None, 0
    while time.monotonic() < deadline:
        snapshot = wait_shared(leg.probes, leg.guard, leg.timeout,
                               lambda value: value["campaign"][0]["phase"] == STRATEGIC)
        campaign = snapshot["campaign"][0]
        now = campaign["world_seconds"]
        began = now if began is None else began
        evidence["world_seconds"] = [began, now]
        leader = next(index for index, value in enumerate(snapshot["campaign"]) if value["local_leader"])
        arrival = campaign["arrival"]
        if arrival["decision"]:
            where = [arrival["x"], arrival["y"], arrival["z"]]
            if arrival["kind"] != BATTLE_DECISION:
                raise SmokeFailure(f"a decision the soak does not answer, at {now // 3600} h: {arrival}")
            print(f"Soak: battle at {where} at {now // 3600} h; entering it.", flush=True)
            leg.enter_battle(arrival, 1 - leader)
            leg.win_here()
            evidence["battles"].append({"sector": where, "world_seconds": now})
            continue
        if campaign.get("contracts_due"):
            decided = decide_ended_contracts(leg)
            print(f"Soak: {len(decided)} ended contract(s) decided at {now // 3600} h.", flush=True)
            evidence["contracts"].append({"world_seconds": now, "decisions": decided})
            continue
        if skip_scene(leg.probes, leg.guard, 60, leg.evidence):
            evidence["scenes"].append(now)
            continue
        if acknowledge_notice(leg):
            evidence["notices"].append(now)
            continue
        if now - began >= days * 24 * 3600:
            return
        if not campaign["compression_active"]:
            last_time = press_run(leg.probes[leader], leg.guard, last_time, leg.evidence)
        time.sleep(1.0)
    raise SmokeFailure(f"{days} game days did not pass within {budget:.0f} s: "
                       f"{(evidence['world_seconds'][1] - evidence['world_seconds'][0]) // 3600} h passed")


def acknowledge_notice(leg):
    """Both clients show the same battle notice: a player clicks it away. The autoresolve window of a battle the
    militia fight alone is run to its end instead. True when there was one."""
    if finish_autoresolve(leg.probes, leg.guard, leg.timeout):
        leg.evidence["autoresolves"] = leg.evidence.get("autoresolves", 0) + 1
        return True
    views = paired_query(leg.probes, "BATTLE_NOTICE_UI", "battle_notice_ui", time.monotonic() + 60, leg.guard)
    if not all(validate_notice(view) for view in views) or notice_scope(views[0]) != notice_scope(views[1]):
        return False
    acknowledge(leg.probes, leg.guard, views, 0, 60, leg.evidence)
    leg.evidence.setdefault("notices_acknowledged", []).append(views[0].get("notice"))
    return True


def sleepers(leg, group):
    """The names of the squad's mercs who are asleep, as the team list shows them; None while a scene or a
    notice that came in the meantime hides the map."""
    from full_engine_coop_installed_travel_refusal import map_assign  # it imports the map probes
    deadline = time.monotonic() + leg.timeout
    squad = [[member["slot"], member["inc"]] for member in group["members"]]
    seen = map_assign(leg.probes[0], leg.guard, deadline, lambda value: not value["shown"] or value["team"]["shown"] and
                      all(any(member["actor"] == actor for member in value["team"]["members"]) for actor in squad),
                      "the team list with the squad")
    if not seen["shown"]:
        return None
    return [member["name"] for member in seen["team"]["members"] if member["actor"] in squad and member["asleep"]]


def put_to_sleep(leg, identity):
    """Everybody in the squad who can sleep goes to sleep, by a click in stock's sleep column. Returns their names."""
    from full_engine_coop_installed_contracts import APPLIED, member_of, sleep_click  # it imports the map probes
    from full_engine_coop_installed_travel_refusal import map_assign
    group = group_with_id(wait_shared(leg.probes, leg.guard, leg.timeout, lambda value: True), identity)
    squad = [[member["slot"], member["inc"]] for member in group["members"]]
    deadline, names = time.monotonic() + leg.timeout, []
    for actor in squad:
        seen = map_assign(leg.probes[0], leg.guard, deadline, lambda value: value["shown"] and value["team"]["shown"] and
                          any(member["actor"] == actor for member in value["team"]["members"]), f"merc {actor} in the list")
        merc = member_of(seen["team"], actor)
        if merc["asleep"] or merc["sleep_changeable"] and \
                sleep_click(leg.probes, leg.guard, leg.timeout, actor)["receipt"]["outcome"] == APPLIED:
            names.append(merc["name"])
    if not names:
        raise SmokeFailure("a merc is too tired to travel, and nobody in the squad can sleep")
    return names


def travel_leg(leg, budget, start, goal, trust_route=False, capture=False, must_fight=True):
    """The squad in `start` travels to `goal`, winning every battle on the way, and the one there."""
    evidence = leg.evidence
    all_battles = evidence.setdefault("battles", [])
    battles, visits = [], []
    evidence.setdefault("visits", []).append(visits)
    orders = evidence.setdefault("route_orders", [])
    identity, ordered, last_time, idle, rest = None, False, 0, None, None
    deadline = time.monotonic() + budget
    while time.monotonic() < deadline:
        snapshot = wait_shared(leg.probes, leg.guard, leg.timeout,
                               lambda value: value["campaign"][0]["phase"] == STRATEGIC)
        campaign = snapshot["campaign"][0]
        leader = next(index for index, value in enumerate(snapshot["campaign"]) if value["local_leader"])
        follower = 1 - leader
        arrival = campaign["arrival"]
        if arrival["decision"]:
            rest = None
            sector = [arrival["x"], arrival["y"], arrival["z"]]
            if arrival["kind"] == NOTICE_DECISION:
                pass_notice(leg, arrival, follower)
                continue
            if arrival["kind"] != BATTLE_DECISION:
                raise SmokeFailure(f"the route met an arrival decision the leg does not take: {arrival}")
            print(f"Battle at {sector} on the way to {goal}; entering it.", flush=True)
            if capture and "decision_screenshots" not in evidence:
                capture_decision(leg, arrival)
            leg.enter_battle(arrival, follower)
            returned = leg.win_here()
            battles.append({"sector": sector, "secured": returned.get("secured_sector")
                            if isinstance(returned, dict) else None, "world_seconds": campaign["world_seconds"]})
            all_battles.append(battles[-1])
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
            if here == goal and not group["between"]:
                if must_fight and not any(battle["sector"] == goal + [0] for battle in battles):
                    raise SmokeFailure(f"the squad reached {goal} without the battle for it")
                evidence["arrived_world_seconds"] = campaign["world_seconds"]
                return
            # A squad on its way never sits in a sector for an hour of running
            # time: that would be a route lost without a battle.
            if group["between"] or idle is None or idle[0] != here:
                idle = (here, campaign["world_seconds"])
            elif ordered and rest is None and campaign["world_seconds"] - idle[1] > IDLE_SECONDS:
                tired = sleepers(leg, group)
                if tired == []:
                    raise SmokeFailure(f"the squad sat in {here} for an hour of running time: its route to {goal} was lost")
                if tired:
                    # Stock ends the trip of a squad in which somebody falls asleep.
                    rest = {"sector": here, "asleep": tired, "from": idle[1]}
                    evidence.setdefault("rests", []).append(rest)
                    print(f"{', '.join(tired)} fell asleep in {here}; the squad rests.", flush=True)
            elif rest is not None and sleepers(leg, group) == []:
                rest["until"] = campaign["world_seconds"]
                rest, idle, ordered = None, None, False
        if skip_scene(leg.probes, leg.guard, 60, evidence):
            continue
        if acknowledge_notice(leg):
            continue
        if campaign.get("contracts_due") and leg.decide_contracts():
            continue
        if not ordered:
            squad = visits[-1] if visits else start
            from full_engine_coop_installed_travel_refusal import SquadTooTired, travel_without_the_wounded
            ordered = True
            try:
                identity, receipt = travel_without_the_wounded(leg.probes, leg.guard, leg.timeout, follower, squad, goal,
                                                               evidence.setdefault("left_behind", []))
                orders.append({"from": squad, "receipt": receipt})
            except SquadTooTired as tired:
                identity = tired.group
                rest = {"sector": squad, "refused": str(tired), "asleep": put_to_sleep(leg, identity),
                        "from": campaign["world_seconds"]}
                evidence.setdefault("rests", []).append(rest)
                print(f"Stock: {tired} {', '.join(rest['asleep'])} sleep in {squad} first.", flush=True)
            continue
        if not campaign["compression_active"]:
            last_time = press_run(leg.probes[leader], leg.guard, last_time, evidence)
        time.sleep(1.0)
    raise SmokeFailure(f"the squad did not take {goal} within {budget:.0f} s "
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
        leg.to_fight, leg.battle_seconds = args.fight_battles, args.battle_seconds
        evidence["starter"] = leg.win_here()
        drassen_leg(leg, args.leg_seconds, args.trust_route, args.decision_screenshot)
        if args.counterattack:
            counterattack_leg(leg, args.leg_seconds)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        print(f"PASS: the squad travelled A9 -> D13 on one stock map order per stretch "
              f"(visits {evidence['visits']}); it won {len(evidence['battles'])} battle(s) on the way "
              f"({[battle['sector'] for battle in evidence['battles']]}), took Drassen's airport, "
              f"{len(evidence.get('fights', []))} of all battles won by fighting, "
              f"{len(evidence['attacks']) if args.counterattack else 'no'} attack(s) on it beaten, and the server "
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
