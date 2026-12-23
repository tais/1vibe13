#!/usr/bin/env python3
"""Installed yes/no question: somebody asks the squad, and either player answers.

Two clients win the starter battle (seeded) and stay in A9. The test host lets the
villager with a name who stands nearest ask to be escorted, through stock's own NPC
action, twice.

1. Stock's box ("Escort ...?", YES and NO) stands on both screens, and the
   campaign's clock stands still. The player who does not lead clicks NO. The box
   goes on both screens, the villager stays a villager and the clock runs again.
2. The villager asks again. The time leader presses Y. The villager is on the team
   for both players, exactly one of them commands them, and they walk where that
   player sends them.

Queued keys and mouse input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import (
    integer, paired_query, qualification_guard, query, validate_action_result, validate_box, validate_ui,
    wait_campaign_box,
)
from full_engine_coop_installed_campaign_status import validate as validate_campaign
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_door_actions import near_door_tiles, owner_of
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import MovementFailure, _Probe, _actor, _states
from full_engine_coop_installed_npc_dialogue import walk_onto
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
ASKED = re.compile(r"\[co-op entry test\] question (\d+) asked: profile=(\d+); grid=(\d+); open=(\d); name=(.+)")
CLOSED = re.compile(r"\[co-op entry test\] question (\d+) closed: escorted=(\d); actor=(\d+):(\d+); squad=(-?\d+)")
KEY_YES = 2             # QUESTION_INPUT: 1 = n, 2 = y, 3 = Enter, 4 = Esc
ANSWER_YES, ANSWER_NO = 27, 28      # CoopCampaignAction


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=240)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def parse_asked(text, number):
    """The host's line about the villager's question of that number, or None."""
    for match in ASKED.finditer(text):
        if int(match.group(1)) == number:
            return {"profile": int(match.group(2)), "grid": int(match.group(3)), "open": match.group(4) == "1",
                    "name": match.group(5).strip()}
    return None


def parse_closed(text, number):
    for match in CLOSED.finditer(text):
        if int(match.group(1)) == number:
            return {"escorted": match.group(2) == "1", "actor": (int(match.group(3)), int(match.group(4))),
                    "squad": int(match.group(5))}
    return None


def validate(value):
    base = {"request", "kind", "ready"}
    fields = {"session", "control_revision", "groups_revision", "question", "enabled", "pending", "box"}
    if (not isinstance(value, dict) or value.get("kind") != "question_ui" or not integer(value.get("request"), 1) or
            type(value.get("ready")) is not bool or set(value) != base | (fields if value["ready"] else set())):
        raise MovementFailure("invalid question UI observation")
    if not value["ready"]:
        return False
    if (any(not integer(value[key], 1) for key in ("session", "control_revision", "groups_revision", "question")) or
            not validate_box(value["box"]) or any(type(value[key]) is not bool for key in ("enabled", "pending")) or
            (value["pending"] and value["enabled"])):
        raise MovementFailure("invalid question UI state or lineage")
    return True


def scope(value):
    return tuple(value[key] for key in ("session", "control_revision", "groups_revision", "question"))


def wait_server(server, guard, deadline, parse, what):
    while time.monotonic() < deadline:
        found = parse(log_text(server))
        if found:
            return found
        guard()
        time.sleep(0.1)
    raise SmokeFailure(f"{what} never came")


def campaigns(probes, guard, deadline):
    values = paired_query(probes, "CAMPAIGN", "campaign", deadline, guard)
    if not all(validate_campaign(value) for value in values):
        raise SmokeFailure("a client lost its campaign")
    return values


def answer(probes, guard, server, timeout, number, yes, evidence):
    """The question on both screens, one answer to it, and what came of it."""
    deadline = time.monotonic() + timeout
    asked = wait_server(server, guard, deadline, lambda text: parse_asked(text, number), f"question {number}")
    if not asked["open"]:
        raise SmokeFailure(f"the villager's box did not stay open for the players: {asked}")
    while True:
        views = paired_query(probes, "QUESTION_UI", "question_ui", deadline, guard)
        if all(validate(value) for value in views) and views[0]["question"] == views[1]["question"]:
            break
        if time.monotonic() > deadline:
            raise SmokeFailure(f"both players never saw question {number}: {views}")
        time.sleep(0.1)
    shown = [wait_campaign_box(lambda probe=probe: query(probe, "QUESTION_UI", "question_ui", deadline, guard), "question_ui",
                               validate, scope, scope(view), deadline, f"Escort {asked['name']}?", ("YES", "NO"))
             for probe, view in zip(probes, views)]
    before = campaigns(probes, guard, deadline)
    time.sleep(2)
    still = campaigns(probes, guard, deadline)
    if any(value["phase"] != 3 or not value["paused"] for value in still) or \
            [value["world_seconds"] for value in still] != [value["world_seconds"] for value in before]:
        raise SmokeFailure(f"the campaign does not wait for the answer: {before}, {still}")
    leader = next(index for index, value in enumerate(still) if value["local_leader"])
    sender = leader if yes else 1 - leader
    ui = query(probes[sender], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
    validate_ui(ui)
    previous = ui["action_result"]["request_id"] if ui["action_result"] else 0
    if yes:
        reply = probes[sender].receive(probes[sender].send("QUESTION_INPUT", *scope(shown[sender]), KEY_YES),
                                       ("question_input", "error"), deadline, guard)
        if reply.get("kind") != "question_input" or not reply.get("queued"):
            raise SmokeFailure(f"Y was not queued: {reply}")
    else:
        x, y, width, height = shown[sender]["box"]["button_no"]
        click(probes[sender], guard, deadline, x + width // 2, y + height // 2, "LEFT")
    while True:
        ui = query(probes[sender], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
        validate_ui(ui)
        result = ui["action_result"]
        if result and result["request_id"] > previous:
            validate_action_result(result)
            break
        if time.monotonic() > deadline:
            raise SmokeFailure(f"the answer to question {number} got no result: {ui}")
        time.sleep(0.05)
    if (result["action"], result["decision"], result["outcome"]) != \
            (ANSWER_YES if yes else ANSWER_NO, views[sender]["question"], 1):
        raise SmokeFailure(f"the server did not take the answer: {result}")
    while any(validate(value) for value in paired_query(probes, "QUESTION_UI", "question_ui", deadline, guard)):
        if time.monotonic() > deadline:
            raise SmokeFailure("the answered question stays on a screen")
        time.sleep(0.05)
    closed = wait_server(server, guard, deadline, lambda text: parse_closed(text, number), f"the end of question {number}")
    if closed["escorted"] != yes:
        raise SmokeFailure(f"the answer {'YES' if yes else 'NO'} left {closed}")
    after = time.monotonic() + 30
    while any(now["world_seconds"] <= then["world_seconds"] for now, then in zip(campaigns(probes, guard, deadline), still)):
        if time.monotonic() > min(after, deadline):
            raise SmokeFailure("the clock stands still after the answer")
        time.sleep(0.2)
    evidence[f"question_{number}"] = {**asked, "id": views[sender]["question"], "answer": "YES" if yes else "NO",
                                      "sender": sender + 1, "leader": leader + 1, "box": shown[sender]["box"], "closed": closed}
    return asked, closed


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the question probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-question-"))
    print(f"Installed question logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "npc_question_escort", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory", JA2_COOP_ENTRY_QUESTION="1"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients)
        probes = [_Probe(client) for client in clients]
        seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
        deadline = time.monotonic() + timeout
        while not _secured_marker_sectors(server):
            if time.monotonic() > deadline:
                raise SmokeFailure("the seeded A9 victory never secured the sector")
            guard()
            time.sleep(0.2)
        answer(probes, guard, server, timeout, 1, False, evidence)
        asked, closed = answer(probes, guard, server, timeout, 2, True, evidence)
        person = closed["actor"]
        deadline = time.monotonic() + timeout
        while True:
            states = _states(probes, deadline, guard)
            here = [any((actor["slot"], actor["inc"]) == person for actor in state["actors"]) for state in states]
            assigned = [person in {tuple(actor) for actor in state.get("assigned", [])} for state in states]
            if all(here) and sum(assigned) == 1:
                break
            if time.monotonic() > deadline:
                raise SmokeFailure(f"{asked['name']} is not one player's: seen {here}, assigned {assigned}")
            time.sleep(0.2)
        owner = owner_of(states, person)
        actor = _actor(states[owner], person)
        tile = walk_onto(probes, guard, owner, actor, near_door_tiles(states[owner], actor["grid"], actor["grid"], 2, 4),
                         timeout, f"{asked['name']} took no step for the player who commands them")
        evidence["escorted"] = {"actor": person, "owner": owner + 1, "from": actor["grid"], "to": tile}
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: {asked['name']} asked twice on both screens with the clock stopped; one player's NO changed nothing, "
              f"the other's YES brought {asked['name']} along, and player {owner + 1} walked them from {actor['grid']} to "
              f"{tile}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed question failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "question-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
