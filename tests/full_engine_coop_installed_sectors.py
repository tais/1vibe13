#!/usr/bin/env python3
"""Installed: two players can enter every sector of Arulco that has a map.

A tour walks along one road; which sectors trip the server or a client depends on
the sector, not on the road. Two clients win the starter battle (seeded) and go
back to the map. Then the test host places the squad in one sector after the other
with stock's own teleport (the single player's Ctrl+T cheat: PlaceGroupInSector),
so stock decides what waits there. A battle is entered from the pre-battle panel
and won (seeded); a quiet sector is entered with stock's Tactical button. Required
for every sector: both clients show it, the players return to the map, and the
checkpoint is written. --sectors for a list, --after to go on behind one. The
palace is left out: its battle ends the campaign. --ambushes makes bloodcats attack
in every sector of the list, which they otherwise do by chance. --scenes starts a
cutaway scene in the minute of every arrival: the players skip it first. --fight: the two
players fight every battle out themselves, with a squad that is patched up at the start of
each of its turns. --stop-in-battle, for one sector: the server is stopped in the battle there,
saves it, and a new server resumes it with everybody where they were. At most twenty soldiers wait in a sector (--garrison) and none come from
next door: other probes see to second waves. Nothing is painted.
"""
import argparse
import json
import os
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_battle_resume import RUN_ROOT_SOURCES, battle_view, resume_battle, stop_and_save_battle
from full_engine_coop_installed_campaign import wait_shared, wait_ui
from full_engine_coop_installed_contracts import skip_scene
from full_engine_coop_installed_drassen_leg import (
    BATTLE_DECISION, CHECKPOINT_MARKER, NOTICE_DECISION, STRATEGIC, acknowledge_notice, pass_notice,
)
from full_engine_coop_installed_exit_grid import tactical_counts, wait_count, wait_tactical
from full_engine_coop_installed_hover import actor_screen
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_tour import TourLeg, sector, slot_problem

ROOT = Path(__file__).resolve().parents[1]
PALACE = [3, 16]
GARRISON = 20
VISIT = re.compile(r"\[co-op entry test\] visit (\d+): sector=(\d+),(\d+) map=(\S+) exists=([01]) enemies=(\d+) decision=([01])")


def all_sectors():
    """Every sector of Arulco but the palace, row by row."""
    return [[x, y] for y in range(1, 17) for x in range(1, 17) if [x, y] != PALACE]


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=120, help="for one step in one sector")
    parser.add_argument("--sectors", default="", help="sectors to visit, in order (all of them without this)")
    parser.add_argument("--after", default="", help="skip everything up to and including this sector")
    parser.add_argument("--ambushes", action="store_true", help="bloodcats attack in each of these --sectors")
    parser.add_argument("--scenes", action="store_true", help="a cutaway scene comes due as the squad arrives")
    parser.add_argument("--fight", action="store_true", help="fight the battles in these --sectors instead of seeding the win")
    parser.add_argument("--stop-in-battle", action="store_true",
                        help="stop the server in the battle of the one --sectors entry, and resume it")
    parser.add_argument("--garrison", type=int, default=GARRISON, help="soldiers on each level of a sector, at most")
    parser.add_argument("--battle-seconds", type=float, default=3600, help="for one battle fought out")
    parser.add_argument("--finale", action="store_true",
                        help="the --sectors end in P3: into the palace from the map, and Deidranna shot there (the fixture opens the palace and fights her battle with its tough squad: JA2_COOP_ENTRY_OPEN_PALACE, JA2_COOP_ENTRY_TOUGH)")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    try:
        args.sectors = [sector(name) for name in args.sectors.split()] or all_sectors()
        if args.after:
            args.sectors = args.sectors[args.sectors.index(sector(args.after)) + 1:]
    except ValueError as error:
        parser.error(str(error))
    if not args.sectors:
        parser.error("no sector is left to visit")
    if args.ambushes and len(args.sectors) > 20:
        parser.error("--ambushes needs --sectors where bloodcats attack")
    if args.fight and len(args.sectors) > 40:
        parser.error("--fight needs --sectors to fight in")
    if args.stop_in_battle and (len(args.sectors) != 1 or args.fight):
        parser.error("--stop-in-battle needs one sector, and no --fight")
    if args.finale and (args.sectors[-1] != [3, 16] or args.stop_in_battle):
        parser.error("--finale needs --sectors that end in P3, and no --stop-in-battle")
    if not 1 <= args.garrison <= 32 or not 60 <= args.battle_seconds <= 14400:
        parser.error("1..32 soldiers, and 60..14400 seconds for a battle")
    return args


def arrange(leg, what):
    """Asks the test host for one of its scenarios (PollScenarioTrigger)."""
    path = leg.run / "server" / "scenario-trigger.txt"
    temporary = path.with_suffix(".tmp")
    temporary.write_text(f"JA2_COOP_SCENARIO_V1 {what}\n", encoding="ascii")
    os.replace(temporary, path)


def arrive(leg, where, number, garrison=0, ambush=False, scene=False):
    """The test host puts the squad there. Returns its line: the map, whether there is one, enemies and a decision.
    With `garrison` at most so many soldiers wait on each level; with `ambush` bloodcats attack; with `scene` a
    cutaway scene starts in the same minute."""
    arrange(leg, f"visit {where[0]} {where[1]} {garrison} {int(ambush)} {int(scene)}")
    deadline = time.monotonic() + leg.timeout
    while time.monotonic() < deadline:
        leg.guard()
        found = [match for match in VISIT.finditer(log_text(leg.server)) if int(match[1]) == number]
        if found:
            match = found[0]
            if [int(match[2]), int(match[3])] != where:
                raise SmokeFailure(f"the test host visited another sector: {match[0]}")
            return {"map": match[4], "exists": match[5] == "1", "enemies": int(match[6]), "decision": match[7] == "1"}
        if skip_scene(leg.probes, leg.guard, 60, leg.evidence) or acknowledge_notice(leg):
            continue
        time.sleep(0.1)
    raise SmokeFailure(f"the squad never arrived in {where}")


def on_the_map(leg, wanted):
    return wait_shared(leg.probes, leg.guard, leg.timeout,
                       lambda value: value["campaign"][0]["phase"] == STRATEGIC and wanted(value))


def enter_quietly(leg, where, meanwhile=None):
    """Stock's Tactical button under the map enters the quiet sector the squad stands in. `meanwhile` happens there
    before the players go back to the map; it returns whether the server already takes them there."""
    from full_engine_coop_installed_map_time import press_exit
    counts, previous = tactical_counts(leg.server, leg.clients), max(_secured_marker_sectors(leg.server), default=0)
    deadline = time.monotonic() + leg.timeout
    wait_ui(leg.probes[1], deadline, leg.guard, lambda value: value["ready"] and value["enabled"] and
            value["decision"] == 0 and value["selected"] != [0, 0] and not value["action_pending"])
    press_exit(leg.probes[1], leg.guard, deadline, "tactical")
    wait_for_marker(leg.server, f"[dedicated] peaceful sector entered ({where[0]},{where[1]},0)", leg.timeout)
    wait_tactical(leg.server, leg.clients, counts, leg.timeout)
    leg.probes = [_Probe(client) for client in leg.clients]
    if not (meanwhile and meanwhile()):
        return_from_secured_sector(leg.probes, leg.guard, leg.server, leg.timeout, hold_seconds=1.0, previous=previous)
    leg.checkpoints += 1
    leg.planned += 1
    wait_count(leg.server, CHECKPOINT_MARKER, leg.checkpoints, leg.timeout)
    leg.readmit()


def check_feet(leg, where):
    """A click at the feet of anybody on the ground means the tile they stand on, on both clients, whatever the
    height of the ground there. Returns how many were looked at."""
    looked, deadline = 0, time.monotonic() + 15
    for index, probe in enumerate(leg.probes):
        while True:
            state = _states(leg.probes, deadline + leg.timeout, leg.guard)[index]
            people = [actor for actor in state["actors"] if actor["life"] > 0 and actor["level"] == 0]
            drawn = [(actor, actor_screen(probe, leg.guard, deadline + leg.timeout, (actor["slot"], actor["inc"]))) for actor in people]
            drawn = [(actor, screen) for actor, screen in drawn if screen and screen["tile"] >= 0]
            wrong = [(actor["grid"], screen["tile"]) for actor, screen in drawn if actor["grid"] != screen["tile"]]
            if drawn and not wrong:
                looked += len(drawn)
                break
            if time.monotonic() > deadline:
                raise SmokeFailure(f"a click at somebody's feet in {name_of(where)} means another tile: {wrong or 'nobody drawn'}")
            time.sleep(0.5)  # somebody may still be walking
    return looked


def visit(leg, where, number, ambush=False, scene=False, garrison=GARRISON, in_battle=None):
    """One sector: arrive, enter, and back to the map. Returns what was there. With `in_battle` the visit ends
    in the battle, with that."""
    scenes = len(leg.evidence.get("scenes_skipped", []))
    seen = arrive(leg, where, number, garrison, ambush, scene)
    if not seen["exists"]:
        return seen
    if ambush and (seen["enemies"] or not seen["decision"]):
        raise SmokeFailure(f"no bloodcats attacked in {name_of(where)}")
    if scene:
        deadline = time.monotonic() + leg.timeout
        while len(leg.evidence.get("scenes_skipped", [])) == scenes:
            leg.guard()
            if time.monotonic() > deadline:
                raise SmokeFailure(f"no scene came before the arrival in {name_of(where)}")
            skip_scene(leg.probes, leg.guard, 60, leg.evidence) or time.sleep(0.1)
    group_here = lambda value: any([group["x"], group["y"]] == where and not group["between"]
                                   for group in value["groups"][0]["groups"])
    snapshot = on_the_map(leg, lambda value: group_here(value) and
                          (not seen["decision"] or value["campaign"][0]["arrival"]["stage"] == 2 or
                           value["campaign"][0]["arrival"]["kind"] == NOTICE_DECISION))
    arrival = snapshot["campaign"][0]["arrival"]
    if arrival["decision"] and arrival["kind"] == NOTICE_DECISION:
        pass_notice(leg, arrival, 1)
        seen["noticed_someone"] = True
        arrival = {"decision": 0}
    if arrival["decision"]:
        if arrival["kind"] != BATTLE_DECISION or [arrival["x"], arrival["y"], arrival["z"]] != where + [0]:
            raise SmokeFailure(f"an arrival decision the probe does not take: {arrival}")
        previous = max(_secured_marker_sectors(leg.server), default=0)
        leg.enter_battle(arrival, 1)
        # Bloodcats nobody has seen yet are a battle too.
        leg.settled()
        if max(_secured_marker_sectors(leg.server), default=0) > previous:
            raise SmokeFailure(f"the server called {name_of(where)} secured before its battle was won")
        seen["entered"] = "battle"
        seen["feet"] = check_feet(leg, where)
        if in_battle:
            in_battle()
            return seen
        leg.win_here()
    else:
        def look():
            seen["feet"] = check_feet(leg, where)
        enter_quietly(leg, where, look)
        seen["entered"] = "quietly"
    return seen


def name_of(where):
    return f"{'ABCDEFGHIJKLMNOP'[where[1] - 1]}{where[0]}"


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the sector probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-sectors-"))
    print(f"Installed sector logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "fought_battles_tough_squad" if args.fight else "seeded_victories_every_sector",
                "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False, "sectors": {}}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       **({"JA2_COOP_ENTRY_TOUGH": "1"} if args.fight or args.finale else {}),
                                       **({"JA2_COOP_ENTRY_OPEN_PALACE": "1"} if args.finale else {})))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}",
                        args.timeout_seconds)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], args.timeout_seconds)
        leg = TourLeg(server, clients, run, args.timeout_seconds, evidence)
        evidence["starter"] = leg.win_here()
        leg.to_fight, leg.battle_seconds = len(args.sectors) if args.fight else 0, args.battle_seconds
        def stop_and_resume():
            """The server saves the battle and stops; another one resumes it, and saves it once more."""
            saved = battle_view(leg.settled()[0])
            stop = evidence["stop"] = {"people": len(saved), "checkpoint": stop_and_save_battle(supervisor, server, clients, run)}
            RUN_ROOT_SOURCES[str(run)] = (ja2_ini, configuration, roots)
            resumed = resume_battle(supervisor, fixture, client_exe, run, environment, args.timeout_seconds,
                                    "server-resumed", saved)
            stop["again"] = stop_and_save_battle(supervisor, resumed[0], resumed[1], run)

        for number, where in enumerate(args.sectors, start=1):
            evidence["under_way_to"] = name_of(where)
            started = time.monotonic()
            seen = evidence["sectors"][name_of(where)] = visit(leg, where, number, args.ambushes, args.scenes, args.garrison,
                                                                 stop_and_resume if args.stop_in_battle else None)
            seen["seconds"] = round(time.monotonic() - started)
            print(f"{name_of(where)}: {seen.get('entered', 'no map')}, {seen['enemies']} enemies, {seen['seconds']} s", flush=True)
            problem = slot_problem(log_text(server))
            if problem:
                raise SmokeFailure(problem)
        if args.stop_in_battle:
            if "stop" not in evidence:
                raise SmokeFailure(f"no battle to stop in: {evidence['sectors']}")
            evidence["passed"] = True
            print(f"PASS: the battle in {name_of(args.sectors[0])} was saved when the server stopped, resumed with all "
                  f"{evidence['stop']['people']} people in their places, and saved once more.", flush=True)
            return 0
        if args.finale:
            from full_engine_coop_installed_finale import finale
            finale(leg, args.timeout_seconds, evidence.setdefault("finale", {}))
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["passed"] = True
        entered = [seen.get("entered") for seen in evidence["sectors"].values()]
        print(f"PASS: both players entered {sum(how is not None for how in entered)} sectors, "
              f"{entered.count('battle')} of them with a battle, and the server stopped with a clean checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed sector probe failed at {evidence.get('under_way_to', 'the starter battle')}: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "sectors-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
