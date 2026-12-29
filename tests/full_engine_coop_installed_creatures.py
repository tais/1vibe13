#!/usr/bin/env python3
"""Installed creature attack: what becomes of the campaign when creatures attack a held town.

Two clients win the starter battle (seeded). The test host then makes Drassen the players', starts the
creature quest there with stock's own function and has stock's own event send five creatures to the
mine's sector (D13) a few minutes later. --who says who is there: `militia` (twelve in each sector of
the town), `nobody`, `squad` (the players' squad, with the server on the map) or `loaded` (the squad,
with the sector loaded: the players shoot the creatures, who are weakened unless --strong). Then the players run
the clock, and answer what they are asked: with `squad` they press Autoresolve in the pre-battle panel, and that
window opens by itself for `militia`. The probe passes when the campaign goes on, both players have read what the
creatures did to a town with nobody in it, and a squad that won finds no creatures when it enters the sector
afterwards; when the campaign does not go on, it writes down what holds it up and whether the server can still
stop and save (docs/COOP_COMPLETION.md, "Creatures in a town").
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import press_battle, query
from full_engine_coop_installed_contracts import press_run, skip_scene
from full_engine_coop_installed_drassen_leg import acknowledge_notice
from full_engine_coop_installed_lamps import enter, pass_scenes
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_secured_stop import halt
from full_engine_coop_installed_sectors import arrange, enter_quietly, on_the_map, visit
from full_engine_coop_installed_tour import TourLeg
from full_engine_coop_installed_use_item import lines, message_log

ROOT = Path(__file__).resolve().parents[1]
D13 = [13, 4]
INFESTED = re.compile(r"\[co-op entry test\] scenario (\d+): infest lair=(\d+) militia=(\d+) at=(\d+)")
AFTER = 45 * 60     # game seconds after the attack that prove the campaign goes on
# What both players read of an attack nobody fought.
TOLD = {"nobody": re.compile(r"Creatures attack and kill \d+ civilians .*D13")}
# The server's lines about an attack that is fought: the panel or the window, and what came of it.
ATTACK = re.compile(r"\[dedicated\] creatures attack: sector=13,4; number=(\d+); encounter=\d+; by=(the players|autoresolve)")
FOUGHT = re.compile(r"\[dedicated\] autoresolve closed: id=\d+; sector=13,4; outcome=(won|captured|lost or left); mercs=(\d+); "
                    r"mercs_killed=(\d+); militia=(\d+); militia_lost=(\d+); enemies=(\d+);")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=240)
    parser.add_argument("--who", choices=("militia", "nobody", "squad", "loaded"), default="militia")
    parser.add_argument("--strong", action="store_true", help="in the loaded sector: creatures as strong as stock's, "
                        "who mostly win; otherwise the first bullet that hits one brings it down")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def campaign_of(leg, index=0):
    return query(leg.probes[index], "CAMPAIGN", "campaign", time.monotonic() + 60, leg.guard)


def answer_panel(leg):
    """The panel of a battle stands: the players press its Autoresolve button. True when they did."""
    ui = query(leg.probes[0], "CAMPAIGN_UI", "campaign_ui", time.monotonic() + 60, leg.guard)
    if not ui["ready"] or not ui["enabled"] or not ui["decision"] or ui["action_pending"] or ui["time_pending"]:
        return False
    pressed = press_battle(leg.probes[0], ui, "autoresolve", time.monotonic() + 60, leg.guard)
    leg.evidence.setdefault("panels", []).append(pressed["panel"])
    return True


def check_the_battle(who, said):
    """What the server said about the attack must fit who was there. Returns whether the town held."""
    attacks, fought = ATTACK.findall(said), FOUGHT.findall(said)
    if len(attacks) != 1 or len(fought) != 1:
        raise SmokeFailure(f"one attack and one battle were expected: {attacks}, {fought}")
    outcome, mercs, _, militia, _, enemies = fought[0]
    if (attacks[0][1] == "the players") != (who == "squad") or (int(mercs) > 0) != (who == "squad") or (
            int(militia) > 0) != (who == "militia") or enemies != attacks[0][0]:
        raise SmokeFailure(f"the wrong battle was fought: {attacks[0]}, {fought[0]}")
    return outcome == "won"


def clock_runs_on(leg, until, seconds, record):
    """The players run the clock whenever it stands, answering what they are asked. True once it is `until`."""
    deadline, last_time, seen = time.monotonic() + seconds, 0, []
    while time.monotonic() < deadline:
        leg.guard()
        now = campaign_of(leg)
        if not now.get("ready", True):
            time.sleep(0.5)
            continue
        if not seen or seen[-1][1:] != [now["world_seconds"], now["paused"], now["pause_locked"]]:
            seen.append([round(seconds - (deadline - time.monotonic())), now["world_seconds"], now["paused"], now["pause_locked"]])
            record["clock"] = seen[-6:]
        if now["world_seconds"] >= until:
            return True
        if (not skip_scene(leg.probes, leg.guard, 60, leg.evidence) and not acknowledge_notice(leg) and
                not answer_panel(leg) and not now["compression_active"]):
            leader = next(index for index in range(2) if campaign_of(leg, index)["local_leader"])
            last_time = press_run(leg.probes[leader], leg.guard, last_time, record)
        time.sleep(1)
    record["campaign"] = {key: value for key, value in campaign_of(leg).items() if not isinstance(value, (list, dict)) or key == "arrival"}
    record["ui"] = {key: value for key, value in query(leg.probes[0], "CAMPAIGN_UI", "campaign_ui", time.monotonic() + 60,
                                                       leg.guard).items() if key in ("ready", "enabled", "decision", "time_result",
                                                                                     "action_result", "box", "message", "status")}
    return False


def read_by_both(leg, wanted):
    """The line about the attack, once in each player's messages."""
    found = []
    for probe in leg.probes:
        told = [text for _, text, _ in lines(message_log(probe, leg.guard, time.monotonic() + 60)) if wanted.search(text)]
        if len(told) != 1:
            raise SmokeFailure(f"a player read {len(told)} lines about the attack instead of one: {told}")
        found += told
    return found[0]


def nobody_lurks(leg, seconds=6):
    """The squad enters the sector afterwards: nobody fights there, and they go back to the map."""
    def look():
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            leg.guard()
            state = _states(leg.probes, time.monotonic() + 60, leg.guard)[0]
            if state["in_combat"]:
                raise SmokeFailure("creatures of the attack that was beaten off still came")
            time.sleep(0.5)
    enter_quietly(leg, D13, look)
    return True


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the creature probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-creatures-"))
    print(f"Installed creature attack logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "creature_attack_on_a_held_town", "seeded_native_fixture": True, "who": args.who,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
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
        leg = TourLeg(server, clients, run, timeout, evidence)
        leg.win_here()
        on_the_map(leg, lambda value: True)
        if args.who in ("squad", "loaded"):
            evidence["visit"] = visit(leg, D13, 1)
            on_the_map(leg, lambda value: True)
        pass_scenes(leg)
        if args.who == "loaded":
            enter(leg, D13)
        arrange(leg, f"infest {12 if args.who == 'militia' else 0} {1 if args.who == 'loaded' else 5}")
        deadline = time.monotonic() + timeout
        while not (infested := INFESTED.search(log_text(server))):
            leg.guard()
            if time.monotonic() > deadline:
                raise SmokeFailure("the test host never settled the creatures")
            time.sleep(0.1)
        attack = int(infested[4]) * 60
        evidence["attack_at"] = attack
        if args.who == "loaded":
            fight = evidence["battle"] = []
            until = time.monotonic() + timeout
            while True:
                leg.guard()
                states = _states(leg.probes, time.monotonic() + 60, leg.guard)
                look = {"in_combat": states[0]["in_combat"], "team": states[0]["team"], "actors": len(states[0]["actors"]),
                        "blocked": states[0]["commands_blocked"]}
                if not fight or fight[-1] != look:
                    fight.append(look)
                    print(f"The sector: {look}", flush=True)
                if states[0]["in_combat"]:
                    break  # win_here passes the enemy's turn and the interrupts
                if time.monotonic() > until:
                    raise SmokeFailure("the creatures never fought the squad in the loaded sector")
                time.sleep(0.5)
            if not args.strong:
                leg.settled()
                arrange(leg, "feeble")
            leg.to_fight = 1  # a seeded win leaves creatures in the sector's count
            leg.win_here()
            print("The squad beat the creatures and went back to the map.", flush=True)
        record = evidence["after_the_attack"] = {}
        going = clock_runs_on(leg, attack + AFTER, 240, record)
        evidence["server_said"] = log_text(server).splitlines()[-25:]
        if not going:
            print(f"The clock stands: {json.dumps(record)[:1500]}", flush=True)
            try:
                supervisor.stop(server, expected_exit=0, timeout_seconds=150)
                evidence["stop"] = "the server stopped and saved"
            except SmokeFailure as error:
                evidence["stop"] = str(error)
            evidence["server_said_at_the_stop"] = log_text(server).splitlines()[-12:]
            for client in clients:
                halt(client)
            raise SmokeFailure(f"the campaign does not go on after the attack; stopping the server: {evidence['stop']}")
        if args.who in TOLD:
            evidence["told"] = read_by_both(leg, TOLD[args.who])
            print(f"Both players read: {evidence['told']}", flush=True)
        if args.who in ("militia", "squad"):
            evidence["held"] = check_the_battle(args.who, log_text(server))
            if evidence.get("autoresolves") != 1 or len(evidence.get("panels", [])) != (args.who == "squad"):
                raise SmokeFailure("the players did not get stock's windows for the attack")
            print(f"The battle in the window: {'won' if evidence['held'] else 'lost'}.", flush=True)
        if args.who == "squad" and evidence["held"]:
            on_the_map(leg, lambda value: True)
            evidence["nobody_lurks"] = nobody_lurks(leg)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=150)
        evidence["passed"] = True
        print(f"PASS: creatures attacked D13 ({args.who}) and the campaign went on.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed creature attack failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "creatures-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
