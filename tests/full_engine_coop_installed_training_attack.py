#!/usr/bin/env python3
"""Installed wall 1: the army attacks a town while a merc trains militia there.

Two clients win the starter battle (seeded) and return to the map. The test
host makes Drassen player-held and puts some of the mercs in D13. The player
who owns the trainer orders Militia > Train through stock's menu and pays the
fee; the leader runs the clock. Once the training has made progress, three
soldiers come from D14. The trainer is on no squad, and before this slice that
battle could not be prepared: the decision stayed unanswerable for good, with
no time and no save. Stock counts the trainer as a defender.

  --answer enter    the trainer and a squad mate stand in D13. Go To Sector: both
                    fight, and the trainer has joined the mate's squad. After the
                    (seeded) victory the players order the training again: the
                    session is still paid and keeps its progress.
  --answer retreat  the trainer is alone and landed there, so has no way back of
                    their own. Retreat: they leave on a squad by stock's first
                    open side (north, C13). The army goes after them, as stock
                    makes it do, and leaves D13.

The stop's checkpoint must be clean. With --stop-while-talking (retreat only) the
server is stopped while the trainer says their arrival line: it waits for the
line to end and then saves, instead of failing that save.

Seeded fixture; queued Screen input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_assign_menu import TRAIN_MILITIA, order_by_menu
from full_engine_coop_installed_assignments import shared_balance, wait_assignment
from full_engine_coop_installed_campaign import (
    apply_time, checkpoint_record, group_with_id, press_battle, qualification_guard, require_applied, wait_shared, wait_ui,
)
from full_engine_coop_installed_contracts import skip_scene
from full_engine_coop_installed_coordination import clock_stopped, leader_of, records, talking, wait_quiet
from full_engine_coop_installed_exit_grid import seed_victory, tactical_counts, wait_count, wait_players_turn, wait_tactical
from full_engine_coop_installed_loaded_attack import run_until_battle
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_secured_stop import halt

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
TIME_PAUSE, TIME_FIVE_MINUTES = 1, 2
RETREAT = 6
BATTLE, STAGE_PREPARED = 3, 2
ON_DUTY, TRAIN_TOWN = 40, 48
D13, C13 = (13, 4), (13, 3)
LINE_STOP = ("[dedicated] stop requested while a merc talks; waiting for the line to end",
             "[dedicated] stop: nobody talks any more; stopping")
SEEDED = re.compile(
    r"\[co-op entry test\] trainer attack seeded: mode=(?P<mode>\w+); trainer=(?P<slot>\d+):(?P<inc>\d+); "
    r"group=(?P<group>\d+):(?P<group_inc>\d+) \((?P<mercs>\d+) mercs\); minute=(?P<minute>\d+)")
SET_OUT = re.compile(r"\[co-op entry test\] trainer attackers set out: group=(?P<group>\d+); attackers=(?P<attackers>\d+); "
                     r"arrival=(?P<arrival>\d+); minute=(?P<minute>\d+)")
TRAINER = re.compile(
    r"\[co-op entry test\] trainer: assignment=(?P<assignment>\d+); group=(?P<group>\d+); sector=(?P<x>\d+),(?P<y>\d+); "
    r"between=(?P<between>\d); percent=(?P<percent>\d+); paid=(?P<paid>\d); enemy-held=(?P<enemy>\d); "
    r"army=(?P<army_x>\d+),(?P<army_y>\d+)>(?P<army_next_x>\d+),(?P<army_next_y>\d+); minute=(?P<minute>\d+)")
ASKED = re.compile(r"\[dedicated\] campaign arrival decision pending: id=(?P<id>\d+); kind=(?P<kind>[\w-]+);")
FAILURE_MARKERS = ("native pre-battle remains pending", "native dialog requires handling", "native battle retreat failed",
                   "[dedicated] final co-op checkpoint failed", "[dedicated] fatal game-loop exception", "co-op runtime failed")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--answer", choices=("enter", "retreat"), default="enter")
    parser.add_argument("--stop-while-talking", action="store_true",
                        help="retreat only: stop the server while the trainer says a line")
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.stop_while_talking and args.answer != "retreat":
        parser.error("--stop-while-talking needs --answer retreat: the trainer talks on arriving in C13")
    return args


def line_stop_problems(text):
    """What is wrong with a stop during a merc's line: it waits once, then goes on (empty when it holds)."""
    found = [text.count(marker) for marker in LINE_STOP]
    if found != [1, 1]:
        return [f"the stop did not wait for the line and then go on: {found}"]
    return [] if text.index(LINE_STOP[0]) < text.index(LINE_STOP[1]) else ["the stop went on before it waited"]


def on_squad(assignment):
    return assignment is not None and 0 <= assignment < ON_DUTY


def log_problems(answer, text):
    """What the server log says is wrong with the attack on the trainer (empty when it holds)."""
    problems = [f"server log has {marker!r}" for marker in FAILURE_MARKERS if marker in text]
    seeded, out, asked, trail = (records(pattern, text) for pattern in (SEEDED, SET_OUT, ASKED, TRAINER))
    if len(seeded) != 1 or len(out) != 1:
        return problems + [f"expected one seeded trainer and one attack: {seeded} {out}"]
    if [row["kind"] for row in asked] != ["battle"]:
        problems.append(f"expected one battle decision: {asked}")
    training = [row for row in trail if row["assignment"] == TRAIN_TOWN and row["minute"] <= out[0]["minute"]]
    after = [row for row in trail if row["minute"] >= out[0]["arrival"]]
    if not training or not training[-1]["percent"] or not training[-1]["paid"]:
        return problems + [f"no paid training was under way when the army came: {training[-1:]}"]
    if not after or after[0]["assignment"] != TRAIN_TOWN:
        return problems + [f"the question alone ended the training: {after[:1]}"]
    started, last = training[-1], after[-1]
    if not any(on_squad(row["assignment"]) for row in after):
        problems.append(f"the battle did not put the trainer on a squad: {last}")
    if answer == "enter":
        if last["assignment"] != TRAIN_TOWN or (last["x"], last["y"]) != D13 or last["enemy"]:
            problems.append(f"the training did not go on in D13 after the victory: {last}")
        if (last["percent"], last["paid"]) != (started["percent"], 1):
            problems.append(f"the session lost its progress or its fee: {started} -> {last}")
    else:
        if not on_squad(last["assignment"]) or (last["x"], last["y"], last["between"]) != (*C13, 0):
            problems.append(f"the trainer is not in C13 on a squad: {last}")
        if (last["army_x"], last["army_y"], last["army_next_x"], last["army_next_y"]) != (*D13, *C13):
            problems.append(f"the army does not go after the trainer, as stock makes it do: {last}")
    return problems


def retreat_problems(group, trainer, seconds):
    """What is wrong with the retreating trainer's walk to C13 (empty when it holds)."""
    problems = []
    if [[member["slot"], member["inc"]] for member in group["members"]] != [trainer]:
        problems.append(f"not the trainer alone: {group['members']}")
    elif not on_squad(group["members"][0]["assignment"]):
        problems.append("the trainer walks on no squad")
    if not group["between"] or (group["x"], group["y"], group["z"]) != (*D13, 0) or (group["next_x"], group["next_y"]) != C13:
        problems.append("the trainer is not on the road from D13 to C13")
    if not group["traverse_minutes"] or group["arrival_minutes"] != seconds // 60 + group["traverse_minutes"]:
        problems.append(f"the walk does not start now: {group['arrival_minutes']} at {seconds}")
    return problems


def group_of(snapshot, actor):
    """The identity of the group `actor` is in, on the first client."""
    for group in snapshot["groups"][0]["groups"]:
        if actor in [[member["slot"], member["inc"]] for member in group["members"]]:
            return [group["slot"], group["inc"]]
    return None


def order_training(probes, owner, trainer, guard, timeout):
    """Militia > Train from the trainer's owner; returns the receipt and the shared balance before and after."""
    before = shared_balance(probes, guard, timeout)
    receipt = order_by_menu(probes[owner], guard, timeout, trainer, TRAIN_MILITIA)
    if not receipt or receipt["outcome"] != 1:
        raise SmokeFailure(f"the militia order was not applied: {receipt}")
    wait_assignment(probes, guard, tuple(trainer), lambda value: value == TRAIN_TOWN, timeout, "TRAIN_TOWN")
    return {"receipt": receipt, "before": before, "after": shared_balance(probes, guard, timeout)}


def walk_to_c13(probes, identity, guard, timeout, evidence):
    """The leader runs the clock until the retreating trainer stands in C13, skipping a scene on the way."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        skip_scene(probes, guard, timeout, evidence)
        snapshot = wait_shared(probes, guard, timeout, lambda value: value["campaign"][0]["phase"] == 2)
        group = group_with_id(snapshot, identity)
        if snapshot["campaign"][0]["arrival"]["decision"]:
            raise SmokeFailure(f"another decision came during the retreat: {snapshot['campaign'][0]['arrival']}")
        if not group["between"]:
            return snapshot
        campaign = snapshot["campaign"][0]
        if clock_stopped(campaign) or (campaign["paused"] and not campaign["pause_locked"]):
            apply_time(probes[leader_of(probes, guard, timeout)], TIME_FIVE_MINUTES, deadline, guard)
        time.sleep(0.2)
    raise SmokeFailure("the retreating trainer never reached C13")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the training-attack probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    enter = args.answer == "enter"
    run = Path(tempfile.mkdtemp(prefix=f"ja2-coop-training-attack-{args.answer}-"))
    print(f"Installed training attack ({args.answer}) logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": f"army_attacks_a_militia_trainer_{args.answer}", "answer": args.answer,
                "seeded_native_fixture": True, "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    server = None
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_TRAINER_ATTACK="squad" if enter else "alone"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients, planned_reconnects=2)
        probes = [_Probe(client) for client in clients]

        def secure(sequence, previous):
            seed_victory(run / "server", wait_players_turn(probes, guard, timeout, evidence), sequence)
            deadline = time.monotonic() + timeout
            while not [value for value in _secured_marker_sectors(server) if value > previous]:
                guard()
                if time.monotonic() > deadline:
                    raise SmokeFailure("the seeded victory never secured the sector")
                time.sleep(0.2)

        # 1. The mercs are in Drassen; the trainer's owner orders the training and pays.
        owned = [[list(actor) for actor in state["assigned"]] for state in _states(probes, time.monotonic() + timeout, guard)]
        secure(1, 0)
        evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)
        wait_count(server, CHECKPOINT_MARKER, 1, timeout)
        wait_for_marker(server, "[co-op entry test] trainer attack seeded", timeout)
        probes = [_Probe(client) for client in clients]
        [seeded] = records(SEEDED, log_text(server))
        evidence["seeded"] = seeded
        trainer = [seeded["slot"], seeded["inc"]]
        owner = next(index for index, actors in enumerate(owned) if trainer in actors)
        wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2 and
                    group_of(snapshot, trainer) is not None)
        evidence["order"] = order_training(probes, owner, trainer, guard, timeout)
        fee = evidence["order"]["before"] - evidence["order"]["after"]
        if fee <= 0:
            raise SmokeFailure(f"the training cost nothing: {evidence['order']}")
        print(f"The trainer trains militia in D13; ${fee} was paid.", flush=True)

        # 2. The leader runs time; the army comes. Both clients can answer.
        asking = run_until_battle(probes, guard, timeout, evidence)
        [out] = records(SET_OUT, log_text(server))
        arrival = asking["campaign"][0]["arrival"]
        evidence["asking"], evidence["attack"] = arrival, out
        if (arrival["kind"], arrival["stage"], arrival["x"], arrival["y"]) != (BATTLE, STAGE_PREPARED, *D13) or \
                asking["campaign"][0]["world_seconds"] != out["arrival"] * 60:
            raise SmokeFailure(f"the attack is not the prepared battle of D13 at minute {out['arrival']}: {asking['campaign'][0]}")
        if arrival["involved"] != seeded["mercs"] or not arrival["native_enter"] or not arrival["native_retreat"]:
            raise SmokeFailure(f"the trainer does not defend D13: {arrival}")
        decision = arrival["decision"]
        leader = leader_of(probes, guard, timeout)
        follower = 1 - leader
        deadline = time.monotonic() + timeout
        ui = wait_ui(probes[follower], deadline, guard,
                     lambda value: value["ready"] and value["enabled"] and value["decision"] == decision)
        print(f"The army reached D13; stock counts {arrival['involved']} defender(s).", flush=True)

        if enter:
            # 3a. Everyone fights; the trainer is on the mate's squad.
            previous = max(_secured_marker_sectors(server), default=0)
            counts = tactical_counts(server, clients)
            press_battle(probes[follower], ui, "go_to_sector", deadline, guard)
            wait_tactical(server, clients, counts, timeout)
            probes = [_Probe(client) for client in clients]
            states = _states(probes, time.monotonic() + timeout, guard)
            fighting = [[list(actor) for actor in state["assigned"]] for state in states]
            evidence["fighting"] = fighting
            if trainer not in fighting[owner] or sum(map(len, fighting)) != seeded["mercs"]:
                raise SmokeFailure(f"the trainer {trainer} does not fight with the others: {fighting}")
            print("Both clients are in the battle of D13, the trainer included.", flush=True)
            checkpoints = log_text(server).count(CHECKPOINT_MARKER)
            secure(2, previous)
            evidence["second_return"] = return_from_secured_sector(probes, guard, server, timeout, previous=previous)
            wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
            probes = [_Probe(client) for client in clients]
            settled = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2 and
                                  not snapshot["campaign"][0]["arrival"]["decision"] and group_of(snapshot, trainer) is not None)
            together = group_with_id(settled, group_of(settled, trainer))
            evidence["after_the_battle"] = together
            if len(together["members"]) != seeded["mercs"] or len({member["assignment"] for member in together["members"]}) != 1 or \
                    not on_squad(together["members"][0]["assignment"]):
                raise SmokeFailure(f"the trainer is not on the mate's squad after the battle: {together}")
            # 4a. The training goes on: its fee was paid.
            evidence["order_again"] = order_training(probes, owner, trainer, guard, timeout)
            if evidence["order_again"]["before"] != evidence["order_again"]["after"]:
                raise SmokeFailure(f"the interrupted session was charged twice: {evidence['order_again']}")
            told = "went to D13, won, and the paid training went on"
        else:
            # 3b. The trainer leaves by stock's first open side.
            before = (ui["action_result"] or {}).get("request_id", 0)
            clicked = press_battle(probes[follower], ui, "retreat", deadline, guard)
            retreated = wait_ui(probes[follower], deadline, guard,
                                lambda value: not value["action_pending"] and value["action_result"] is not None and
                                value["action_result"]["request_id"] > before)
            require_applied(retreated["action_result"], clicked["ui"], RETREAT, decision=decision)
            leaving = wait_shared(probes, guard, timeout, lambda snapshot: not snapshot["campaign"][0]["arrival"]["decision"] and
                                  group_of(snapshot, trainer) is not None and
                                  group_with_id(snapshot, group_of(snapshot, trainer))["between"])
            identity = group_of(leaving, trainer)
            group = group_with_id(leaving, identity)
            evidence["leaving"] = group
            problems = retreat_problems(group, trainer, leaving["campaign"][0]["world_seconds"])
            if problems:
                raise SmokeFailure("; ".join(problems))
            print("The trainer left D13 for C13.", flush=True)
            # 4b. They arrive.
            arrived = walk_to_c13(probes, identity, guard, timeout, evidence)
            evidence["arrived"] = group_with_id(arrived, identity)
            arrived_minute = arrived["campaign"][0]["world_seconds"] // 60
            if (evidence["arrived"]["x"], evidence["arrived"]["y"]) != C13:
                raise SmokeFailure(f"the trainer did not arrive in C13: {evidence['arrived']}")
            told = "retreated, and the trainer reached C13"
        if args.stop_while_talking:
            deadline = time.monotonic() + 10
            while not talking(log_text(server)):
                if time.monotonic() > deadline:
                    raise SmokeFailure("the trainer said nothing on arriving in C13")
                time.sleep(0.02)
            supervisor.stop(server, expected_exit=0, timeout_seconds=120)
            for client in clients:
                halt(client)
            problems = line_stop_problems(log_text(server))
            if problems:
                raise SmokeFailure("; ".join(problems))
            told += "; the server, stopped during their line, waited for it and saved"
        else:
            apply_time(probes[leader_of(probes, guard, timeout)], TIME_PAUSE, time.monotonic() + timeout, guard)
            wait_quiet(server, guard, timeout)
            for client in clients:
                supervisor.stop(client, expected_exit=0, timeout_seconds=30)
            supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        final = checkpoint_record(run / "server-state")
        evidence["final_checkpoint"] = final
        if final["save_header"]["world_loaded"] or final["world_minutes"] < (out["arrival"] if enter else arrived_minute):
            raise SmokeFailure(f"the stop's checkpoint does not hold the finished campaign: {final}")
        problems = log_problems(args.answer, log_text(server))
        evidence["problems"] = problems
        if problems:
            raise SmokeFailure("; ".join(problems))
        evidence["passed"] = True
        print(f"PASS ({args.answer}): {out['attackers']} soldiers came for the trainer in D13 at minute {out['arrival']}; "
              f"the players {told}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = f"{type(error).__name__}: {error}"
        if server is not None:
            evidence["server_exit"] = server.process.poll()
            evidence["server_tail"] = log_text(server).splitlines()[-15:]
        print(f"Installed training attack ({args.answer}) failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "training-attack-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")
        print(f"evidence: {run / 'training-attack-evidence.json'}", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
