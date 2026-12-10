#!/usr/bin/env python3
"""Installed auto-bandage (5.6): stock's Alt+A in a secured sector.

Two clients win the starter battle in A9 (seeded) and A9 stays loaded for
peaceful play. Then, through the shipping Screen's keys:

1. Nobody bleeds. Alt+A on client A raises stock's question ("Apply first aid
   automatically?") in stock's YES/NO box (11.24) and sends nothing; Enter
   asks the server, which answers with stock BeginAutoBandage's own check:
   refused, "No one needs first aid." in stock's OK box on client A, which a
   click on OK closes. Nothing starts.
2. The test host wounds one of client B's mercs through the stock damage path
   (gunfire, so it bleeds) and gives it a first-aid kit.
3. Alt+A then Esc on client B: the box goes away and nothing is sent.
4. Alt+A then stock's Y on client B: the server runs stock auto-bandage. While it
   runs both clients show it, the clock holds and every tactical command waits
   (stock masks all input): a move from client A is not sent. It ends at
   stock's completion: the merc no longer bleeds on either client, the clock
   moved by stock's own charge for it (5 seconds a frame, at most 125) and
   then runs again.
5. The host wounds one of client A's mercs; Alt+A, Enter on client A, and Esc
   while it runs stops it (stock's Esc): the server ends it as stopped, with
   the merc still bleeding, and the clock runs again.

A session is a few server frames, so the server runs at a low frame cap
(JA2_MAX_FPS, recorded in the evidence) to leave time for the checks while it
runs. Seeded victory and seeded wounds. Queued Screen input and replicated
state, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_camera import press
from full_engine_coop_installed_campaign import paired_query, qualification_guard
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_map_time import middle
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _actor, _states
from full_engine_coop_installed_peaceful_sector import _input, _secured_marker_sectors, _ui
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
WOUNDED = re.compile(r"\[co-op entry test\] wounded: actor=(\d+):(\d+); health=(-?\d+); bleeding=(-?\d+); kit=(\d+)")
STARTED = re.compile(r"\[dedicated\] auto-bandage started at (\d+) seconds")
ENDED = re.compile(r"\[dedicated\] auto-bandage ended \((\w+)\) at (\d+) seconds")
AUTO_BANDAGE, STOP_AUTO_BANDAGE = 22, 23
NATIVE_REJECTED, REFUSED_NOT_NEEDED = 6, 2
# RETURN_MAP_INPUT keys.
ENTER, ESC = 2, 3
NOT_NEEDED_TEXT = "No one needs first aid."
# Stock's YES/NO box for BeginAutoBandage's question (11.24).
QUESTION_TEXT = "Apply first aid automatically?"
PROMPT_KEYS = ("armed", "exit_armed", "edge_armed")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=600)
    parser.add_argument("--server-max-fps", type=int, default=10)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 1800:
        parser.error("timeout must be 1..1800 seconds")
    if not 2 <= args.server_max_fps <= 60:
        parser.error("the server frame cap must be 2..60")
    return args


def wounds(text):
    """Every wound the test host reported, in order: ((slot, inc), health, bleeding, kit)."""
    return [((int(m[1]), int(m[2])), int(m[3]), int(m[4]), int(m[5])) for m in WOUNDED.finditer(text)]


def sessions(text):
    """Every server auto-bandage start (seconds) and end (why, seconds), in order."""
    return [int(m[1]) for m in STARTED.finditer(text)], [(m[1], int(m[2])) for m in ENDED.finditer(text)]


def bleeding(states, merc):
    """The bleeding both clients show for `merc`, or None while they differ."""
    values = {_actor(state, merc)["bleeding"] for state in states}
    return values.pop() if len(values) == 1 else None


def campaign_ui(probe, guard, deadline):
    reply = probe.receive(probe.send("CAMPAIGN_UI"), "campaign_ui", deadline, guard)
    if reply.get("kind") != "campaign_ui":
        raise SmokeFailure(f"malformed campaign controls reply: {reply}")
    return reply


def wait_ui(probe, guard, deadline, predicate, what, within=20):
    until = min(deadline, time.monotonic() + within)
    seen = None
    while time.monotonic() < until:
        seen = _ui(probe, deadline, guard)
        if seen.get("ready") is True and predicate(seen):
            return seen
        guard()
        time.sleep(0.1)
    raise SmokeFailure(f"the secured-sector controls never showed {what}: {seen}")


def ask(probe, guard, deadline):
    """Stock's Alt+A: the question comes up on this client and nothing is sent."""
    before = campaign_ui(probe, guard, deadline).get("action_result")
    press(probe, guard, deadline, "ALT_A")
    ui = wait_ui(probe, guard, deadline, lambda value: value["bandage_armed"] and value["box"]["shown"],
                 "stock's auto-bandage question")
    if any(ui[key] for key in PROMPT_KEYS) or ui["pending"]:
        raise SmokeFailure(f"Alt+A armed more than stock's question: {ui}")
    if ui["box"]["text"] != QUESTION_TEXT or ui["box"]["button_count"] != 2:
        raise SmokeFailure(f"Alt+A did not ask in stock's YES/NO box: {ui['box']}")
    if campaign_ui(probe, guard, deadline).get("action_result") != before:
        raise SmokeFailure("Alt+A sent a campaign action before the answer")
    return ui


def wound(server, server_root, merc, guard, timeout):
    """The test host wounds `merc` (bleeding, with a kit in hand); returns its report."""
    count = len(wounds(log_text(server)))
    trigger = server_root / "wound-trigger.request"
    trigger.write_text(f"{merc[0]} {merc[1]}\n", encoding="ascii")
    trigger.rename(server_root / "wound-trigger.txt")
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        reported = wounds(log_text(server))
        if len(reported) > count:
            report = reported[count]
            if report[0] != merc or report[2] <= 0:
                raise SmokeFailure(f"the host did not leave {merc} bleeding: {report}")
            return {"health": report[1], "bleeding": report[2], "kit": report[3]}
        if "[co-op entry test] wound refused" in log_text(server):
            raise SmokeFailure(f"the host refused to wound {merc}")
        guard()
        time.sleep(0.1)
    raise SmokeFailure(f"the host never wounded {merc}")


def wait_bleeding(probes, guard, deadline, merc, predicate, what):
    seen = None
    while time.monotonic() < deadline:
        seen = bleeding(_states(probes, deadline, guard), merc)
        if seen is not None and predicate(seen):
            return seen
        time.sleep(0.2)
    raise SmokeFailure(f"both clients never showed {merc} {what}: {seen}")


def wait_started(server, count, guard, deadline):
    """The server's start of session number `count` (seconds)."""
    while time.monotonic() < deadline:
        starts, ends = sessions(log_text(server))
        if len(starts) >= count:
            if len(starts) > count:
                raise SmokeFailure(f"auto-bandage started more than once: {starts}")
            return starts[count - 1]
        guard()
        time.sleep(0.02)
    raise SmokeFailure("the server never started auto-bandage")


def wait_ended(server, count, guard, deadline):
    """The server's end of session number `count`: (why, seconds)."""
    while time.monotonic() < deadline:
        starts, ends = sessions(log_text(server))
        if len(ends) >= count:
            return ends[count - 1]
        guard()
        time.sleep(0.05)
    raise SmokeFailure("auto-bandage never ended")


def wait_running(probes, guard, deadline, started):
    """Both clients show auto-bandage running, the clock held where it started."""
    seen = None
    while time.monotonic() < deadline:
        seen = paired_query(probes, "CAMPAIGN", "campaign", deadline, guard)
        if all(value.get("auto_bandage") for value in seen):
            if any(not value["paused"] or value["world_seconds"] != started for value in seen):
                raise SmokeFailure(f"the clock did not hold while auto-bandage ran: {seen}")
            return seen
        time.sleep(0.02)
    raise SmokeFailure(f"the clients never showed auto-bandage running: {seen}")


def wait_clock_runs(probes, guard, deadline, after):
    """Both clients show the clock running past `after` again (stock's UnPauseGame)."""
    seen = None
    while time.monotonic() < deadline:
        seen = paired_query(probes, "CAMPAIGN", "campaign", deadline, guard)
        if all(not value.get("auto_bandage") and value["world_seconds"] > after for value in seen):
            return [value["world_seconds"] for value in seen]
        time.sleep(0.2)
    raise SmokeFailure(f"the clock did not run again after auto-bandage: {seen}")


def healthy_merc(state):
    merc = next((tuple(actor) for actor in state["assigned"] if _actor(state, tuple(actor))["life"] >= 40), None)
    if merc is None:
        raise SmokeFailure("the player has no healthy merc to wound")
    return merc


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("auto-bandage probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-auto-bandage-"))
    print(f"Installed auto-bandage logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
    for name in ("server-state", "client-a-state", "client-b-state"):
        make_private_directory(run / name)
    evidence = {"qualification_scope": "seeded_victory_seeded_wounds_auto_bandage", "seeded_native_fixture": True,
                "physical_input_verified": False, "queued_key_input": True, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        evidence["server_max_fps"] = args.server_max_fps
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_MAX_FPS=str(args.server_max_fps)))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients)
        probes = [_Probe(client) for client in clients]

        # The starter battle in A9: a seeded victory; A9 stays loaded.
        evidence["starter_trigger"] = seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline and not _secured_marker_sectors(server):
            guard()
            time.sleep(0.1)
        if not _secured_marker_sectors(server):
            raise SmokeFailure("A9 was not secured for peaceful play")
        for probe in probes:
            wait_ui(probe, guard, deadline, lambda value: value["enabled"], "the secured sector", within=timeout)

        # 1. Nobody bleeds: stock's own check refuses, with its own words.
        states = _states(probes, deadline, guard)
        squad = [tuple(merc) for state in states for merc in state["assigned"]]
        if any(_actor(states[0], merc)["bleeding"] for merc in squad):
            raise SmokeFailure("a merc already bleeds after the seeded victory")
        evidence["question_a"] = ask(probes[0], guard, deadline)
        if _ui(probes[1], deadline, guard)["bandage_armed"]:
            raise SmokeFailure("stock's question came up on the other player's screen too")
        _input(probes[0], evidence["question_a"], ENTER, deadline, guard)
        result = None
        until = min(deadline, time.monotonic() + 30)
        while time.monotonic() < until:
            result = campaign_ui(probes[0], guard, deadline).get("action_result")
            if result and result["action"] == AUTO_BANDAGE:
                break
            time.sleep(0.1)
        if not result or result["action"] != AUTO_BANDAGE:
            raise SmokeFailure("client A never received an answer to its auto-bandage")
        evidence["refusal"] = result
        if result["outcome"] != NATIVE_REJECTED or result["native_detail"] != REFUSED_NOT_NEEDED:
            raise SmokeFailure(f"with nobody bleeding the server did not answer stock's 'not needed': {result}")
        refusal = wait_ui(probes[0], guard, deadline,
                          lambda value: value["box"]["shown"] and value["box"]["button_count"] == 1,
                          "stock's refusal box")["box"]
        evidence["refusal_notice"] = refusal["text"]
        if refusal["text"] != NOT_NEEDED_TEXT:
            raise SmokeFailure(f"client A's OK box did not say stock's refusal: {refusal}")
        # A click on stock's OK button closes it.
        click(probes[0], guard, deadline, *middle(refusal["button"]), "LEFT")
        wait_ui(probes[0], guard, deadline, lambda value: not value["box"]["shown"], "the refusal box closed")
        if sessions(log_text(server))[0]:
            raise SmokeFailure("auto-bandage started with nobody bleeding")

        # 2. A wound: one of client B's mercs bleeds, with a kit in hand.
        patient = healthy_merc(states[1])
        evidence["patient"] = list(patient)
        evidence["wound"] = wound(server, run / "server", patient, guard, timeout)
        evidence["bleeding_before"] = wait_bleeding(probes, guard, deadline, patient, lambda value: value > 0,
                                                    "bleeding")

        # 3. Alt+A then Esc on client B: the question goes away, nothing sent.
        question = ask(probes[1], guard, deadline)
        _input(probes[1], question, ESC, deadline, guard)
        wait_ui(probes[1], guard, deadline, lambda value: not value["bandage_armed"], "the question answered no")
        time.sleep(1.5)
        if sessions(log_text(server))[0] or campaign_ui(probes[1], guard, deadline).get("action_result"):
            raise SmokeFailure("Esc on stock's question still sent auto-bandage")
        evidence["esc_answers_no"] = True

        # 4. Alt+A then stock's Y on client B: stock auto-bandage runs to completion.
        question = ask(probes[1], guard, deadline)
        press(probes[1], guard, deadline, "Y")
        sent = time.monotonic()
        started = wait_started(server, 1, guard, deadline)
        evidence["running"] = wait_running(probes, guard, deadline, started)
        # Every tactical command waits meanwhile (the world delta shows it a
        # frame or two after the campaign status): client A's move is not sent.
        states = _states(probes, deadline, guard)
        while not all(state["commands_blocked"] for state in states):
            if sessions(log_text(server))[1]:
                raise SmokeFailure("tactical commands stayed open until auto-bandage ended")
            time.sleep(0.02)
            states = _states(probes, deadline, guard)
        mover = next(tuple(merc) for merc in states[0]["assigned"] if tuple(merc) != patient)
        grid = _actor(states[0], mover)["grid"]
        target = grid + 1 if grid % states[0]["columns"] < states[0]["columns"] - 1 else grid - 1
        move = probes[0].receive(probes[0].send("MOVE", mover[0], mover[1], target), "move", deadline, guard)
        evidence["blocked_move"] = move
        if move.get("submitted"):
            raise SmokeFailure(f"a move was sent while auto-bandage ran: {move}")
        if sessions(log_text(server))[1]:
            raise SmokeFailure("auto-bandage ended before the checks while it ran; lower --server-max-fps")
        ended = wait_ended(server, 1, guard, deadline)
        evidence["first_session"] = {"started": started, "ended": list(ended),
                                     "real_seconds": round(time.monotonic() - sent, 2)}
        if ended[0] != "complete":
            raise SmokeFailure(f"auto-bandage did not run to stock's completion: {ended}")
        charged = ended[1] - started
        if not 0 < charged <= 125 or charged % 5:
            raise SmokeFailure(f"the clock did not move by stock's auto-bandage charge: {started} -> {ended[1]}")
        evidence["bleeding_after"] = wait_bleeding(probes, guard, time.monotonic() + 30, patient,
                                                   lambda value: value == 0, "bandaged")
        evidence["clock_after_first"] = wait_clock_runs(probes, guard, time.monotonic() + 30, ended[1])
        if _actor(_states(probes, deadline, guard)[0], mover)["grid"] != grid:
            raise SmokeFailure("the refused move still moved the merc")

        # 5. Esc while it runs stops it (stock's Esc).
        second = healthy_merc(_states(probes, deadline, guard)[0])
        evidence["second_patient"] = list(second)
        evidence["second_wound"] = wound(server, run / "server", second, guard, timeout)
        wait_bleeding(probes, guard, deadline, second, lambda value: value > 0, "bleeding")
        question = ask(probes[0], guard, deadline)
        _input(probes[0], question, ENTER, deadline, guard)
        sent = time.monotonic()
        started = wait_started(server, 2, guard, deadline)
        wait_running(probes, guard, deadline, started)
        press(probes[0], guard, deadline, "ESC")
        ended = wait_ended(server, 2, guard, deadline)
        evidence["second_session"] = {"started": started, "ended": list(ended),
                                      "real_seconds": round(time.monotonic() - sent, 2)}
        if ended[0] != "stopped":
            raise SmokeFailure(f"Esc did not stop auto-bandage: {ended}")
        if not 0 < ended[1] - started <= 125 or (ended[1] - started) % 5:
            raise SmokeFailure(f"the clock did not move by stock's charge for the stopped run: {started} -> {ended[1]}")
        evidence["bleeding_after_stop"] = wait_bleeding(probes, guard, time.monotonic() + 30, second,
                                                        lambda value: value > 0, "still bleeding after the stop")
        evidence["clock_after_stop"] = wait_clock_runs(probes, guard, time.monotonic() + 30, ended[1])

        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        first, second_run = evidence["first_session"], evidence["second_session"]
        print(f"PASS: with nobody bleeding Alt+A, Enter got stock's OK box \"{evidence['refusal_notice']}\", closed "
              f"by a click on OK; stock's YES/NO box answered with Esc sent nothing; with Y it ran stock auto-bandage "
              f"with the clock held at {first['started']} and a move "
              f"refused, to stock's completion (bleeding {evidence['bleeding_before']} -> 0, clock charged "
              f"{first['ended'][1] - first['started']} s, then running: {evidence['clock_after_first']}); a second "
              f"run stopped by Esc after {second_run['ended'][1] - second_run['started']} s charged, the merc still "
              f"bleeding {evidence['bleeding_after_stop']}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed auto-bandage failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "auto-bandage-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
