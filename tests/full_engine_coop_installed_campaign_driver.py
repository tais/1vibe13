#!/usr/bin/env python3
"""Installed campaign driver (0.3): Omerta to Drassen in one two-player campaign.

Chains the qualified legs in one campaign, each from the state the last one
left, through stock Screen input only:
1. the starter battle at A9 (a seeded victory), held for peaceful play;
2. Omerta's story (the steps of full_engine_coop_installed_npc_dialogue.py):
   Fatima, Enrico's letter, Miguel's basement, Ira joins, back on the map at
   A9, where stock's militia box shows Train grey (no facility in Omerta);
3. the trip to Drassen (full_engine_coop_installed_drassen_leg.py): A9 to the
   airport D13, every battle on the way entered and won (seeded victories);
4. militia training in the real Drassen through stock's assignment menu
   (S2f; the O key is gone): each member's Militia > Train is recorded, an
   order where stock offers it (YES to the fee; the stock fee leaves the
   shared balance) or nothing sent where its Train line is not green (the
   seeded Drassen probe proves the paid training itself);
5. with --counterattack: the rest of Drassen is taken, whoever trains militia
   stays at it, the queen sends her army, and the attack on the airport is
   beaten (counterattack_leg of the Drassen leg);
   with --days N then the clock runs N more game days, and what comes is
   answered as players would (soak_leg): a battle entered and won, a scene
   skipped, a notice acknowledged, ended contracts decided in stock's menu
   (a week if the bank holds it, else a day, else dismissed); any other
   decision stops the run with what it was; with --onward "F8 H13" the squad
   then travels on to each of those sectors in turn, winning every battle on
   the way, and ended contracts met on the road are decided as in the soak;
   with --resume the server then stops, starts again from the save, both
   players join again, and one more day is played;
6. the server stops with a clean checkpoint.
Victories are seeded, except the first N after Omerta with --fight-battles N,
which the two players win by fighting; with --tough the fight fixture's squad
fights them (a rifle, a veteran's skills, patched up each turn). Queued Screen input, not physical OS input or pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_assign_menu import TRAIN_MILITIA, order_by_menu
from full_engine_coop_installed_assignments import shared_balance
from full_engine_coop_installed_campaign import checkpoint_record, paired_query, wait_shared
from full_engine_coop_installed_drassen_leg import (
    D13, STRATEGIC, Leg, counterattack_leg, decide_ended_contracts, drassen_leg, hold_leg, soak_leg, travel_leg,
)
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_finale import PALACE, finale
from full_engine_coop_installed_movement import _states
from full_engine_coop_installed_npc_dialogue import (
    FATIMA, IRA, follow_into_a10, follow_npc_once, follow_to_hideout, give_letter, leave_basement, letter_holder,
    miguel_reads_letter, militia_in_omerta, recruit_npc, settle_basement, talk_to_npc,
)
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
APPLIED = 1
# militia_in_omerta's guard: the planned reconnects Omerta's story makes.
OMERTA_RECONNECTS = 4


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--leg-seconds", type=float, default=1800)
    parser.add_argument("--counterattack", action="store_true",
                        help="go on: take the rest of Drassen and beat the queen's attack on it")
    parser.add_argument("--days", type=int, default=0,
                        help="with --counterattack: then run the clock so many more game days and answer what comes")
    parser.add_argument("--onward", default="",
                        help="with --counterattack: then the squad travels on to each of these sectors (\"F8 H13\")")
    parser.add_argument("--resume", action="store_true",
                        help="then stop, start again from the save, and play one more day")
    parser.add_argument("--fight-battles", type=int, default=0,
                        help="the first so many battles after Omerta are won by fighting instead of seeded")
    parser.add_argument("--battle-seconds", type=float, default=3600, help="the budget of one such fight")
    parser.add_argument("--finale", action="store_true",
                        help="with --onward ending in P3: into the palace from the map, and Deidranna shot there (the fixture opens the palace and fights her battle with its tough squad: JA2_COOP_ENTRY_OPEN_PALACE, JA2_COOP_ENTRY_TOUGH)")
    parser.add_argument("--tough", action="store_true",
                        help="the fought battles with the fight fixture's squad: a rifle, a veteran's skills, patched up "
                             "at the start of each turn (JA2_COOP_ENTRY_TOUGH)")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if not 60 <= args.leg_seconds <= 7200:
        parser.error("the Drassen leg's budget must be 60..7200 seconds")
    if not 0 <= args.fight_battles <= 20 or not 60 <= args.battle_seconds <= 14400:
        parser.error("0..20 battles of 60..14400 seconds can be fought")
    if args.tough and not args.fight_battles:
        parser.error("--tough is for --fight-battles")
    if not 0 <= args.days <= 14 or (args.days and not args.counterattack):
        parser.error("--days is 0..14 and goes on from --counterattack")
    try:
        args.onward = [sector_of(name) for name in args.onward.split()]
    except ValueError as error:
        parser.error(str(error))
    if args.onward and not args.counterattack:
        parser.error("--onward goes on from --counterattack")
    if args.finale and (not args.onward or args.onward[-1] != PALACE or args.resume):
        parser.error("--finale needs an --onward trip that ends in P3, and no --resume")
    return args


def sector_of(name):
    """A sector's name as the map shows it ("F8") as [x, y]."""
    row, column = name[:1].upper(), name[1:]
    if row not in "ABCDEFGHIJKLMNOP" or not column.isdigit() or not 1 <= int(column) <= 16:
        raise ValueError(f"not a sector: {name}")
    return [int(column), "ABCDEFGHIJKLMNOP".index(row) + 1]


def squads(snapshot):
    """The players' squads as a save keeps them: where each is and who is in it (handles are a process's own)."""
    return sorted((group["x"], group["y"], group["z"], group["between"],
                   tuple(sorted(member["profile"] for member in group["members"])))
                  for group in snapshot["groups"][0]["groups"])


def resume_and_go_on(supervisor, run, fixture, client_exe, environment, timeout, saved, budget, evidence, tough=False):
    """The players stop for the night and go on the next day: the server starts again from the save in the same
    state directory, both clients join with their own identities, the campaign is where it was saved, and one
    more day is played as in the soak."""
    checkpoint = checkpoint_record(run / "server-state")
    port = free_loopback_port()
    server = supervisor.start("server-resumed", server_command(fixture, run / "server-state", port, "resume"),
                              run / "server", dict(environment, JA2_COOP_ENTRY_TEST_MODE="resumed-victory",
                                                   **({"JA2_COOP_ENTRY_TOUGH": "1"} if tough else {})))
    wait_for_marker(server, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{port}", timeout)
    clients = [supervisor.start(f"{name}-resumed", client_command(client_exe, run / f"{name}-state", port), run / name,
                                environment, driven=True) for name in ("client-a", "client-b")]
    for client in clients:
        wait_for_marker(client, READY_MARKER, timeout)
    leg = Leg(server, clients, run, timeout, evidence)
    # The seeded victories' trigger files go on from the first server's.
    leg.sequence = len(list((run / "server").glob("controlled-battle-trigger.request.*")))
    restored = wait_shared(leg.probes, leg.guard, timeout, lambda value: value["campaign"][0]["phase"] == STRATEGIC)
    world = restored["campaign"][0]["world_seconds"]
    evidence.update({"checkpoint": checkpoint, "world_seconds": world, "squads": squads(restored)})
    if restored["campaign"][0]["session"] == saved["campaign"][0]["session"]:
        raise SmokeFailure("the resumed campaign kept the stopped session")
    if world // 60 != checkpoint["world_minutes"] or squads(restored) != squads(saved):
        raise SmokeFailure(f"the campaign did not come back as saved: minute {world // 60} of "
                           f"{checkpoint['world_minutes']}, squads {squads(restored)} of {squads(saved)}")
    print(f"Resumed at hour {world // 3600} with the squads where they were; one more day.", flush=True)
    soak_leg(leg, budget, 1)
    for client in clients:
        supervisor.stop(client, expected_exit=0, timeout_seconds=30)
    supervisor.stop(server, expected_exit=0, timeout_seconds=120)
    soak = evidence["soak"]
    return (f"resumed from the save at hour {world // 3600}, one more day: {len(soak['battles'])} battle(s), "
            f"{len(soak['contracts'])} contract round(s)")


def omerta(leg, timeout, evidence):
    """Omerta's story from the secured A9; returns the probes on the map at A9."""
    server, probes, guard = leg.server, leg.probes, leg.guard
    states = _states(probes, time.monotonic() + timeout, guard)
    if letter_holder(states[1]) and not letter_holder(states[0]):
        probes = list(reversed(probes))
    evidence["acting_client"] = probes[0].managed.name
    talk_to_npc(probes, guard, server, FATIMA, timeout, evidence, from_afar=True)
    give_letter(probes, guard, timeout, evidence)
    follow_npc_once(probes, guard, server, FATIMA, timeout, evidence)
    ordered = [probe.managed for probe in probes]
    probes, guard = follow_into_a10(probes, guard, server, ordered, leg.run / "server", timeout, evidence)
    probes, guard = follow_to_hideout(probes, guard, server, ordered, timeout, evidence)
    miguel_reads_letter(probes, guard, server, timeout, evidence)
    settle_basement(probes, guard, timeout, evidence)
    recruit_npc(probes, guard, server, IRA, timeout, evidence)
    probes, guard = leave_basement(probes, guard, server, ordered, timeout, evidence)
    probes, guard = militia_in_omerta(probes, guard, server, ordered, timeout, evidence)
    return probes


def squad_members(leg, group, timeout):
    groups = paired_query(leg.probes, "GROUPS", "groups", time.monotonic() + timeout, leg.guard)[0]["groups"]
    squad = [value for value in groups if [value["slot"], value["inc"]] == group]
    return [[member["slot"], member["inc"]] for member in squad[0]["members"]] if squad else []


def drassen_militia_orders(leg, timeout, evidence):
    """Every squad member's Militia > Train at D13 through stock's assignment
    menu: an order where stock offers it (applied, or a refusal by the
    server's own gate), nothing sent where Train is not green (stock's
    refusal box or a grey line). As in stock, an applied training assignment
    takes the merc off the squad, so the squad is read again before each."""
    group = evidence["omerta"]["a9_group"]
    members = squad_members(leg, group, timeout)
    before = shared_balance(leg.probes, leg.guard, timeout)
    tried, attempts = [], []
    for _ in range(2 * len(members) + 2):
        pending = [member for member in squad_members(leg, group, timeout) if member not in tried]
        if not pending:
            break
        actor = pending[0]
        receipt = order_by_menu(leg.probes[0], leg.guard, timeout, actor, TRAIN_MILITIA)
        tried.append(actor)
        attempt = {"actor": actor, "offered": receipt is not None,
                   "outcome": receipt["outcome"] if receipt else None,
                   "native_detail": receipt["native_detail"] if receipt else None}
        if receipt and receipt["outcome"] == APPLIED:
            deadline = time.monotonic() + timeout
            while actor in squad_members(leg, group, timeout):
                if time.monotonic() > deadline:
                    raise SmokeFailure(f"the trainer {actor} stayed on the squad")
                time.sleep(0.5)
            attempt["left_squad"] = True
        attempts.append(attempt)
    if sorted(tried) != sorted(members):
        raise SmokeFailure(f"not every squad member's militia box was tried: {tried} of {members}")
    after = shared_balance(leg.probes, leg.guard, timeout)
    applied = [attempt for attempt in attempts if attempt["outcome"] == APPLIED]
    if applied and after >= before:
        raise SmokeFailure(f"an applied militia order left the balance at {before} -> {after}")
    if not applied and after != before:
        raise SmokeFailure(f"refused militia orders changed the balance {before} -> {after}")
    return {"members": len(members), "attempts": attempts, "balance": [before, after], "applied": len(applied),
            "not_offered": sum(1 for attempt in attempts if not attempt["offered"])}


def militia_step(result):
    """The summary of drassen_militia_orders' result."""
    return (f"Drassen militia: {result['applied']} of {result['members']} members trained, "
            f"{result['not_offered']} not offered by stock's menu")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("campaign driver requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-campaign-driver-"))
    print(f"Installed campaign driver logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_victories_omerta_story_and_drassen_leg_one_campaign",
                "seeded_native_fixture": True, "physical_input_verified": False, "paint_verified": False,
                "passed": False, "steps": []}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       **({"JA2_COOP_ENTRY_TOUGH": "1"} if args.tough or args.finale else {}),
                                       **({"JA2_COOP_ENTRY_OPEN_PALACE": "1"} if args.finale else {})))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        leg = Leg(server, clients, run, timeout, evidence.setdefault("drassen", {}))

        # 1. The starter battle, held for peaceful play: Omerta's story starts in A9.
        # Seeded: the squad has no medical kit, and a merc who bleeds out on the
        # way to Fatima ends the story. The Drassen leg fights this battle.
        leg.sequence += 1
        seed_victory(run / "server", leg.settled(), leg.sequence)
        deadline = time.monotonic() + timeout
        while not _secured_marker_sectors(server):
            if time.monotonic() > deadline:
                raise SmokeFailure("the seeded A9 victory never secured the sector")
            time.sleep(0.2)
        evidence["steps"].append("starter battle won; A9 secured")

        # 2. Omerta's story, back on the map at A9.
        probes = omerta(leg, timeout, evidence.setdefault("omerta", {}))
        evidence["steps"].append("Omerta: letter given, Miguel read it, Ira joined, back at A9; "
                                 "militia Train grey (no facility)")

        # 3. The trip to Drassen from where Omerta left the squad.
        leg.adopt(probes, OMERTA_RECONNECTS)
        leg.to_fight, leg.battle_seconds = args.fight_battles, args.battle_seconds
        drassen_leg(leg, args.leg_seconds)
        battles = [battle["sector"] for battle in evidence["drassen"]["battles"]]
        evidence["steps"].append(f"Drassen: travelled A9 -> D13, won {battles}")

        # 4. Militia orders in the real Drassen.
        evidence["drassen_militia"] = drassen_militia_orders(leg, timeout, evidence)
        evidence["steps"].append(militia_step(evidence["drassen_militia"]))

        # 5. The queen wants Drassen back.
        if args.counterattack:
            if squad_members(leg, evidence["omerta"]["a9_group"], timeout):
                counterattack_leg(leg, args.leg_seconds)
            else:
                hold_leg(leg, args.leg_seconds, D13)
            evidence["steps"].append(f"{len(evidence['drassen']['attacks'])} attack(s) on Drassen beaten")
            if args.days:
                soak_leg(leg, args.leg_seconds * args.days, args.days)
                soak = evidence["drassen"]["soak"]
                evidence["steps"].append(
                    f"{args.days} more day(s): {len(soak['battles'])} battle(s), {len(soak['contracts'])} contract "
                    f"decision round(s), {len(soak['scenes'])} scene(s), {len(soak['notices'])} notice(s)")
            if args.onward:
                # A trip of days meets ended contracts: they are decided as in the soak.
                onward = evidence["drassen"].setdefault("onward_contracts", [])
                leg.decide_contracts = lambda: onward.append(decide_ended_contracts(leg)) or True
                here = D13
                for goal in args.onward:
                    travel_leg(leg, args.leg_seconds, here, goal, must_fight=False)
                    here = goal
                names = " -> ".join(f"{'ABCDEFGHIJKLMNOP'[y - 1]}{x}" for x, y in [D13] + args.onward)
                evidence["steps"].append(f"onward {names}, {len(onward)} contract round(s) on the way")
            if args.finale:
                finale(leg, timeout, evidence.setdefault("finale", {}))
                evidence["steps"].append(f"Deidranna shot in her palace ({len(evidence['finale']['shots'])} "
                                         "shot(s)); the campaign is won on both clients")

        # 6. A clean stop.
        saved = (wait_shared(leg.probes, leg.guard, timeout, lambda value: value["campaign"][0]["phase"] == STRATEGIC)
                 if args.resume else None)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        if args.resume:
            # 7. The next evening: on from the save.
            evidence["steps"].append(resume_and_go_on(supervisor, run, fixture, client_exe, environment, timeout, saved,
                                                      args.leg_seconds, evidence.setdefault("resumed", {}), args.tough))
        evidence["passed"] = True
        fought = len(evidence["drassen"].get("fights", []))
        evidence["steps"].append(f"{fought} of all battles won by fighting")
        print("PASS: one campaign, " + "; ".join(evidence["steps"]) + "; the server stopped with a clean checkpoint.",
              flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed campaign driver failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "campaign-driver-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
