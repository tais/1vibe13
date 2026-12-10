#!/usr/bin/env python3
"""Installed paid militia training in Drassen.

Two clients win the starter battle (seeded) and return to the strategic map.
The test host then makes Drassen (B13-D13, a militia-training town in the 1.13
data) player-held through the stock liberation call, with full loyalty and
some volunteers, moves the squad to D13 and gives its first merc enough
leadership (a seeded state: the real campaign leg would walk there and fight).
A player opens that merc's assignment menu on the team list, picks Militia >
Train and answers stock's fee question YES (S2f; the O key is gone): the
server runs the stock militia gate, charges the stock fee from the shared
balance and sets the stock TRAIN_TOWN assignment; both clients show the
assignment and the lower balance. Then the time leader runs the clock until
the stock training completes and Drassen has militia (the session is seeded at
95%, so the first training hour finishes it). The finished session takes the
stock "no" answer to continuing: the trainer stands down on both clients, and
the server still stops with a clean checkpoint. Queued Screen input and
replicated state, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_assign_menu import TRAIN_MILITIA, order_by_menu
from full_engine_coop_installed_assignments import shared_balance, wait_assignment
from full_engine_coop_installed_campaign import qualification_guard, query, scoped_input, wait_ui
from full_engine_coop_installed_contracts import KEY_PAUSE, press_run, ready_campaigns, skip_scene
from full_engine_coop_installed_battle_notice import scope as notice_scope, validate as validate_notice
from full_engine_coop_installed_campaign import paired_query
from full_engine_coop_installed_militia_battle import acknowledge
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
SEEDED = re.compile(r"\[co-op entry test\] drassen seeded: group=(\d+); leader=(\d+):(\d+); loyalty=(\d+); "
                    r"volunteers=(-?\d+); balance=(-?\d+)")
NATIVE_TRAIN_TOWN = 48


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
    group, slot, inc, loyalty, volunteers, balance = (int(value) for value in match.groups())
    return {"group": group, "leader": [slot, inc], "loyalty": loyalty, "volunteers": volunteers, "balance": balance}


def militia_count(text):
    """The last Drassen militia count the test host logged, or None."""
    counts = re.findall(r"\[co-op entry test\] drassen militia: (\d+)", text)
    return int(counts[-1]) if counts else None


def time_runs_again(probes, guard, leader, timeout, evidence):
    """After the session the leader runs time and the clock must move: no
    native box may hold the campaign paused (the stock update box locks it).
    Returns (world seconds before, after)."""
    deadline = time.monotonic() + timeout
    campaigns = ready_campaigns(probes, guard, deadline)
    evidence["after_session_status"] = [{"pause_locked": value["pause_locked"], "paused": value["paused"],
                                         "compression_active": value["compression_active"]} for value in campaigns]
    before = campaigns[0]["world_seconds"]
    last_time = 0
    while time.monotonic() < deadline:
        campaigns = ready_campaigns(probes, guard, deadline)
        if campaigns[0]["world_seconds"] - before >= 300:
            return before, campaigns[0]["world_seconds"]
        if skip_scene(probes, guard, 60, evidence):
            continue
        if not campaigns[0]["compression_active"]:
            last_time = press_run(probes[leader], guard, last_time, evidence)
        time.sleep(2.0)
    raise SmokeFailure(f"time did not run after the session: {evidence['after_session_status']}; "
                       f"outcomes {evidence.get('run_outcomes')}; refusals {evidence.get('run_refusals')}")


def pause_time(probes, guard, leader, timeout):
    """The leader pauses; returns once both clients show the clock standing
    still (enemy patrols near Drassen would otherwise attack while the probe
    waits, and a pending arrival decision rightly holds every checkpoint)."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        ui = query(probes[leader], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
        if ui.get("ready") and ui["enabled"] and not ui["time_pending"] and not ui["action_pending"]:
            scoped_input(probes[leader], ui, KEY_PAUSE, deadline, guard)
            break
        time.sleep(0.2)
    else:
        raise SmokeFailure("the leader could not press pause")
    while time.monotonic() < deadline:
        first = ready_campaigns(probes, guard, deadline)
        time.sleep(3)
        second = ready_campaigns(probes, guard, deadline)
        if all(not value["compression_active"] for value in second) and \
                [value["world_seconds"] for value in first] == [value["world_seconds"] for value in second]:
            return second[0]["world_seconds"]
    raise SmokeFailure("the clock never stopped after the leader paused")


def order_militia(probe, guard, timeout, leader):
    """Militia > Train in the leader's assignment menu, YES to the fee; returns the receipt."""
    receipt = order_by_menu(probe, guard, timeout, leader, TRAIN_MILITIA)
    if receipt is None:
        raise SmokeFailure(f"stock's menu did not offer militia training to merc {leader}")
    return receipt


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("Drassen militia probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-drassen-militia-"))
    print(f"Installed Drassen militia logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_drassen_paid_militia_training", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_DRASSEN="1", JA2_COOP_INVENTORY_DIAGNOSTIC="1"))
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
        wait_for_marker(server, "[co-op entry test] drassen seeded", timeout)
        seed = parse_seed(log_text(server))
        evidence["seed"] = seed
        if not seed:
            raise SmokeFailure("the Drassen fixture did not report its seed")
        time.sleep(2)
        balance_before = shared_balance(probes, guard, timeout)
        receipt = order_militia(probes[0], guard, timeout, seed["leader"])
        evidence["receipt"] = receipt
        if receipt["outcome"] != 1:
            raise SmokeFailure(f"the militia order was not applied: {receipt}")
        balance_after = shared_balance(probes, guard, timeout, lambda balance: balance < balance_before)
        evidence["balance"] = {"before": balance_before, "after": balance_after}
        group, native = wait_assignment(probes, guard, tuple(seed["leader"]),
                                        lambda value: value == NATIVE_TRAIN_TOWN, timeout, "TRAIN_TOWN")
        evidence["assignment"] = {"group": group, "native": native}
        # The time leader runs the clock until the stock training adds militia.
        campaigns = ready_campaigns(probes, guard, time.monotonic() + timeout)
        leader = next(index for index, value in enumerate(campaigns) if value["local_leader"])
        last_time = 0
        trained = None
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            count = militia_count(log_text(server))
            if count:
                trained = count
                break
            if skip_scene(probes, guard, 60, evidence):
                continue
            # A campaign notice (Omerta, left empty by the seeded move, can be
            # retaken) holds the clock until a player acknowledges it.
            views = paired_query(probes, "BATTLE_NOTICE_UI", "battle_notice_ui", deadline, guard)
            if all(validate_notice(view) for view in views) and notice_scope(views[0]) == notice_scope(views[1]):
                acknowledge(probes, guard, views, 0, 60, evidence)
                evidence.setdefault("notices_acknowledged", []).append(views[0].get("notice"))
                continue
            campaigns = ready_campaigns(probes, guard, deadline)
            if any(value["arrival"]["decision"] for value in campaigns):
                raise SmokeFailure(f"an arrival decision interrupted the training: {campaigns[0]['arrival']}")
            if not campaigns[0]["compression_active"]:
                last_time = press_run(probes[leader], guard, last_time, evidence)
            time.sleep(2.0)
        if not trained:
            raise SmokeFailure("the training never produced militia in Drassen")
        evidence["militia"] = trained
        # The finished session takes the stock "no" answer: the trainer stands down.
        stood = wait_assignment(probes, guard, tuple(seed["leader"]), lambda value: value != NATIVE_TRAIN_TOWN,
                                timeout, "the trainer standing down")
        evidence["after_session"] = {"group": stood[0], "native": stood[1]}
        evidence.pop("run_outcomes", None)
        evidence.pop("run_refusals", None)
        evidence["time_after_session"] = time_runs_again(probes, guard, leader, 120, evidence)
        evidence["paused_at"] = pause_time(probes, guard, leader, 60)
        # The campaign must still save afterwards: the trainers' stock
        # "training complete" lines finish and a stop checkpoints cleanly.
        time.sleep(15)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        print(f"PASS: in seeded Drassen the militia order was applied: the stock fee of "
              f"${balance_before - balance_after} left the shared balance ({balance_before} -> {balance_after}) and "
              f"both clients show the merc on TRAIN_TOWN; the stock training then put {evidence['militia']} militia in "
              f"D13; the trainer stood down, time ran again ({evidence['time_after_session'][0]} -> "
              f"{evidence['time_after_session'][1]}) and the server stopped with a clean checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed Drassen militia failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "drassen-militia-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
