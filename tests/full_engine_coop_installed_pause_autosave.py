#!/usr/bin/env python3
"""Installed autosave on the time leader's pause, with players connected.

Two clients win the starter battle (seeded) and return to the map, which saves
the campaign. The time leader runs the clock and pauses at once: too soon after
that save, so the server only notes the pause autosave is not due. Once the
autosave interval has passed (60 s here, --checkpoint-autosave-seconds=60; ten
minutes by default), the leader runs the clock and pauses again: the server
saves the campaign at the paused world minute through the drain a map return
uses, both clients reconnect, and they come back on the map, paused at that
minute, with the same time leader. Seeded victory only; queued Screen input,
not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import apply_time, qualification_guard
from full_engine_coop_installed_contracts import ready_campaigns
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
NOT_DUE = re.compile(r"\[dedicated\] pause autosave not due: (\d+) s since the last save")
SAVED = re.compile(r"\[dedicated\] pause autosave committed at world minute (\d+); clients reconnect")
SKIPPED = "[dedicated] pause autosave skipped:"
KEY_PAUSE, KEY_FIVE_MINUTES = 13, 14
PAUSE, FIVE_MINUTES = 1, 2
# The shortest interval the server takes; the other probes keep the ten-minute
# default, so their pauses stay clear of autosave reconnects.
AUTOSAVE_INTERVAL_SECONDS = 60
AUTOSAVE_OPTION = f"--checkpoint-autosave-seconds={AUTOSAVE_INTERVAL_SECONDS}"


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def autosaves(text):
    """The server's pause autosave lines: ([seconds of each not-due pause], [world minute of each save])."""
    return [int(value) for value in NOT_DUE.findall(text)], [int(value) for value in SAVED.findall(text)]


def leader_index(campaigns):
    leaders = [index for index, value in enumerate(campaigns) if value["local_leader"]]
    return leaders[0] if len(leaders) == 1 else None


def run_and_pause(probes, leader, guard, timeout, previous_id):
    """The leader's stock time keys: five minutes a second, then pause. Returns the pause's request id."""
    _, running = apply_time(probes[leader], KEY_FIVE_MINUTES, FIVE_MINUTES, time.monotonic() + timeout, guard,
                            previous_id)
    time.sleep(1)
    _, paused = apply_time(probes[leader], KEY_PAUSE, PAUSE, time.monotonic() + timeout, guard,
                           running["time_result"]["request_id"])
    return paused["time_result"]["request_id"]


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("pause-autosave probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-pause-autosave-"))
    print(f"Installed pause-autosave logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_native_victory_pause_autosave", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new") +
                                  [AUTOSAVE_OPTION], run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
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
        saved_at = time.monotonic()
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]
        before = ready_campaigns(probes, guard, time.monotonic() + timeout)
        leader = leader_index(before)
        if leader is None:
            raise SmokeFailure("exactly one client must hold the time controls")

        # 1. A pause soon after the map return's save: not due, no save.
        request = run_and_pause(probes, leader, guard, timeout, 0)
        deadline = time.monotonic() + 15
        while not autosaves(log_text(server))[0]:
            if time.monotonic() > deadline:
                raise SmokeFailure("the early pause left no 'not due' note on the server")
            time.sleep(0.2)
        early, saves = autosaves(log_text(server))
        evidence["early_pause"] = {"not_due_seconds": early, "saves": saves}
        if saves or early[0] >= AUTOSAVE_INTERVAL_SECONDS:
            raise SmokeFailure(f"a pause soon after the last save must not save: {evidence['early_pause']}")

        # 2. Two checkpoint intervals later the leader's pause saves the campaign.
        rest = AUTOSAVE_INTERVAL_SECONDS + 3 - (time.monotonic() - saved_at)
        if rest > 0:
            time.sleep(rest)
        request = run_and_pause(probes, leader, guard, timeout, request)
        paused = ready_campaigns(probes, guard, time.monotonic() + timeout)
        minute = paused[leader]["world_seconds"] // 60
        deadline = time.monotonic() + timeout
        while not autosaves(log_text(server))[1]:
            if SKIPPED in log_text(server):
                raise SmokeFailure("the pause autosave was skipped: " +
                                   next(line for line in log_text(server).splitlines() if SKIPPED in line))
            if time.monotonic() > deadline:
                raise SmokeFailure("the leader's pause after the interval never saved the campaign")
            time.sleep(0.2)
        saved_minute = autosaves(log_text(server))[1][0]
        evidence["autosave"] = {"world_minute": saved_minute, "paused_minute": minute}
        if saved_minute != minute:
            raise SmokeFailure(f"the autosave must hold the paused minute: {evidence['autosave']}")

        # 3. Both clients reconnect, on the map, paused at that minute, same leader.
        # (The guard counts the autosave's reconnect itself.)
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            after = ready_campaigns(probes, guard, deadline)
            if all(value["phase"] == 2 and value["paused"] for value in after):
                break
            time.sleep(0.2)
        else:
            raise SmokeFailure("the clients did not come back on the paused map after the autosave")
        evidence["after"] = [{key: value[key] for key in ("phase", "paused", "world_seconds", "leader", "local_leader")}
                             for value in after]
        if (any(value["world_seconds"] // 60 != saved_minute for value in after) or
                leader_index(after) != leader or after[0]["leader"] != after[1]["leader"]):
            raise SmokeFailure(f"the reconnected clients lost the paused minute or the leader: {evidence['after']}")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: a pause {early[0]} s after the map return's save did not save; after {AUTOSAVE_INTERVAL_SECONDS} "
              f"s the leader's pause saved the campaign at world minute {saved_minute}, and both clients reconnected "
              f"to the paused map with the same leader.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed pause autosave failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "pause-autosave-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
