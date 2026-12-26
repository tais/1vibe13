#!/usr/bin/env python3
"""Installed finished assignment: a repair job ends and time still runs.

Two clients win the starter battle (seeded) and return to the strategic map.
The test host gives one A9 merc a toolkit, enough mechanical skill and a
slightly worn gun (a seeded state). A player orders Repair > Items through
stock's assignment menu on the team list (S2f; the O key is gone); the
server applies the stock assignment and both clients show REPAIR. The time
leader runs the clock until the stock repair finishes: the stock code then
raises its "assignment finished" update box, which in single player waits for
a click with the campaign pause-locked. In dedicated co-op the server stops
time without a pause lock and both players see the box on their own maps. They
answer it in the same moment (Continue and Stop): the first answer counts and
the box goes for both. Then the leader can run time again, and a stop still
checkpoints cleanly. Queued Screen input and replicated state, not physical OS
input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_assign_menu import order_by_menu
from full_engine_coop_installed_assignments import wait_assignment
from full_engine_coop_installed_battle_notice import scope as notice_scope, validate as validate_notice
from full_engine_coop_installed_campaign import paired_query, qualification_guard
from full_engine_coop_installed_contracts import press_run, ready_campaigns, skip_scene
from full_engine_coop_installed_drassen_militia import pause_time, time_runs_again
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_map_time import map_key
from full_engine_coop_installed_militia_battle import acknowledge
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
SEEDED = re.compile(r"\[co-op entry test\] repair seeded: actor=(\d+):(\d+); gun=(\d+); status=(-?\d+); "
                    r"toolkit=(-?\d+)")
UPDATE = re.compile(r"\[dedicated\] assignment update \(reason (\d+)\): ([^;]*); time compression stopped, "
                    r"no pause lock")
REPAIR = 4  # DedicatedCoopAssignmentKind::Repair
NATIVE_REPAIR = 45
NO_BOX, TOLD_BOX, GEAR_BOX, UPDATE_BOX = range(4)  # CoopClientMapBoxesDrawn::Kind


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=600)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def parse_seed(text):
    match = SEEDED.search(text)
    if not match:
        return None
    slot, inc, gun, status, toolkit = (int(value) for value in match.groups())
    return {"actor": [slot, inc], "gun": gun, "status": status, "toolkit": toolkit}


def parse_update(text):
    """The first assignment update the server reported instead of the box."""
    match = UPDATE.search(text)
    return {"reason": int(match.group(1)), "names": match.group(2)} if match else None


def map_boxes(probes, guard, deadline, word=None):
    """The boxes of the shared book on both maps; `word` HOLD keeps the test clients from answering them."""
    requests = [probe.send("MAP_BOXES", *([word] if word else [])) for probe in probes]
    return [probe.receive(request, "map_boxes", deadline, guard) for probe, request in zip(probes, requests)]


def same_update(boxes):
    """Both maps show the same update box, with its merc, its words and its two buttons."""
    return (all(box["box"] == UPDATE_BOX and box["mercs"] > 0 and box["text"] and len(box["buttons"]) == 2 for box in boxes) and
            len({(box["number"], box["mercs"], box["text"]) for box in boxes}) == 1)


def answer_update(probes, guard, leader, timeout):
    """Both players answer the update box in the same moment: Continue and Stop. It goes for both."""
    deadline = time.monotonic() + timeout
    boxes = map_boxes(probes, guard, deadline)
    while not same_update(boxes):
        if time.monotonic() > deadline:
            raise SmokeFailure(f"the players never saw the same update box: {boxes}")
        for probe, box in zip(probes, boxes):
            if box["box"] == TOLD_BOX:
                map_key(probe, guard, deadline, "ENTER")
        time.sleep(0.2)
        boxes = map_boxes(probes, guard, deadline)
    shown = boxes[0]
    requests = [probe.send("MAP_KEY", "SPACE" if index == leader else "ESC") for index, probe in enumerate(probes)]
    for probe, request in zip(probes, requests):
        probe.receive(request, "map_key", deadline, guard)
    while any(box["box"] == UPDATE_BOX and box["number"] == shown["number"] for box in boxes):
        if time.monotonic() > deadline:
            raise SmokeFailure(f"the update box stood after both answers: {boxes}")
        time.sleep(0.2)
        boxes = map_boxes(probes, guard, deadline)
    time.sleep(2)
    boxes = map_boxes(probes, guard, deadline, "ANSWER")
    if any(box["box"] == UPDATE_BOX and box["number"] == shown["number"] for box in boxes):
        raise SmokeFailure(f"the answered update box came back: {boxes}")
    return {"number": shown["number"], "mercs": shown["mercs"], "text": shown["text"]}


def run_until_update(probes, guard, server, leader, timeout, evidence):
    """The leader runs the clock until the server reports the finished job."""
    deadline = time.monotonic() + timeout
    last_time = 0
    while time.monotonic() < deadline:
        update = parse_update(log_text(server))
        if update:
            return update
        if skip_scene(probes, guard, 60, evidence):
            continue
        views = paired_query(probes, "BATTLE_NOTICE_UI", "battle_notice_ui", deadline, guard)
        if all(validate_notice(view) for view in views) and notice_scope(views[0]) == notice_scope(views[1]):
            acknowledge(probes, guard, views, 0, 60, evidence)
            continue
        campaigns = ready_campaigns(probes, guard, deadline)
        if any(value["arrival"]["decision"] for value in campaigns):
            raise SmokeFailure(f"an arrival decision interrupted the repair: {campaigns[0]['arrival']}")
        if not campaigns[0]["compression_active"]:
            last_time = press_run(probes[leader], guard, last_time, evidence)
        time.sleep(1.0)
    raise SmokeFailure(f"the repair never finished: run outcomes {evidence.get('run_outcomes')}")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("assignment-done probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-assignment-done-"))
    print(f"Installed assignment-done logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_repair_assignment_finishes_without_pause_lock",
                "seeded_native_fixture": True, "physical_input_verified": False, "paint_verified": False,
                "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_REPAIR="1"))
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
            time.sleep(0.2)
        evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)
        wait_count(server, CHECKPOINT_MARKER, 1, timeout)
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]
        wait_for_marker(server, "[co-op entry test] repair seeded", timeout)
        seed = parse_seed(log_text(server))
        evidence["seed"] = seed
        if not seed or seed["toolkit"] < 0 or seed["status"] >= 100:
            raise SmokeFailure(f"the repair fixture did not report a usable seed: {seed}")
        time.sleep(2)
        # Any player may reassign any merc on the map; stock's menu gives the order.
        receipt = order_by_menu(probes[0], guard, timeout, seed["actor"], REPAIR)
        evidence["receipt"] = receipt
        if not receipt or receipt["outcome"] != 1 or receipt["destination"] != [REPAIR, 0]:
            raise SmokeFailure(f"stock's menu did not order the repair, or it was not applied: {receipt}")
        group, native = wait_assignment(probes, guard, tuple(seed["actor"]), lambda value: value == NATIVE_REPAIR,
                                        timeout, "REPAIR")
        evidence["assignment"] = {"group": group, "native": native}
        campaigns = ready_campaigns(probes, guard, time.monotonic() + timeout)
        leader = next(index for index, value in enumerate(campaigns) if value["local_leader"])
        map_boxes(probes, guard, time.monotonic() + timeout, "HOLD")
        evidence["update"] = run_until_update(probes, guard, server, leader, timeout, evidence)
        evidence["box"] = answer_update(probes, guard, leader, 60)
        evidence.pop("run_outcomes", None)
        evidence.pop("run_refusals", None)
        evidence["time_after_update"] = time_runs_again(probes, guard, leader, 120, evidence)
        evidence["paused_at"] = pause_time(probes, guard, leader, 60)
        time.sleep(5)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        before, after = evidence["time_after_update"]
        print(f"PASS: merc {seed['actor'][0]}:{seed['actor'][1]} repaired its gun on the players' order; the server "
              f"reported the finished job ({evidence['update']['names']}); both players saw stock's box and answered it "
              f"together; time ran again "
              f"({before} -> {after}) and the server stopped with a clean checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed assignment done failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "assignment-done-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
