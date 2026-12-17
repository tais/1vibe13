#!/usr/bin/env python3
"""Installed crash in Miguel's basement, then a resume.

Two clients win the starter battle in A9 (seeded) and follow Fatima to her
hideout; the server takes the squad down to Miguel's basement through its
checkpointed traversal. Stock's fade-out down there edits A10: the crate moves
off the trapdoor tile and the trapdoor shows (DoneFadeOutActionBasement). The
server makes those edits to A10's map temp file once A10 is unloaded, before
the descent's checkpoint.

With the squad in the basement the server is killed (SIGKILL, as a crash), so
no newer checkpoint is written. The resumed server (test host, plain resume:
no seed) has the squad on the map in A10, and a player enters A10 from the
map. The test host must report the crate moved and the trapdoor shown, and the
trapdoor must work as in the exit-grid probe: both clients see it through the
server's live exit-grid table, and a click opens stock's exit menu whose OK
walks a merc onto it and takes the squad down. The trapdoor is tried before
the surface is checked, so a failing run also tells whether a crate left on
the trapdoor tile blocks the way. Last, a stop in the basement saves cleanly.

Seeded victory only; queued Screen input, not physical OS input or painted
pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import (
    checkpoint_record, paired_query, qualification_guard, wait_shared, wait_ui,
)
from full_engine_coop_installed_exit_grid import (
    mercs_in, seed_victory, tactical_counts, take_trapdoor, wait_tactical,
)
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_npc_dialogue import (
    FATIMA, HIDEOUT_ACCEPTED, follow_into_a10, follow_npc_once, follow_to_hideout, give_letter, letter_holder,
    talk_to_npc,
)
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_secured_stop import halt, start_clients

ROOT = Path(__file__).resolve().parents[1]
SURFACE = re.compile(r"\[co-op entry test\] hideout surface world=(\d+) entry=(-?\d+) crate-at-entry=([01]) "
                     r"crate-at-final=([01]) trapdoor=([01])")
# Stock A10 before Fatima's hideout: the crate hides the trapdoor tile. After
# stock's fade-out down: the crate on its final tile and the trapdoor shown.
COVERED = {"crate_at_entry": True, "crate_at_final": False, "trapdoor": False}
OPENED = {"crate_at_entry": False, "crate_at_final": True, "trapdoor": True}


def parse_surfaces(text):
    """Every hideout-surface report in a server log, oldest first."""
    return [{"world": int(world), "entry": int(entry), "crate_at_entry": at_entry == "1",
             "crate_at_final": at_final == "1", "trapdoor": trapdoor == "1"}
            for world, entry, at_entry, at_final, trapdoor in SURFACE.findall(text)]


def surface_state(report):
    return {key: report[key] for key in ("crate_at_entry", "crate_at_final", "trapdoor")}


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


def wait_until(guard, timeout, ready, failure):
    deadline = time.monotonic() + timeout
    while not ready():
        guard()
        if time.monotonic() > deadline:
            raise SmokeFailure(failure)
        time.sleep(0.2)


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("hideout resume probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-hideout-resume-"))
    print(f"Installed hideout resume logs: {run}", flush=True)
    for name in ("server", "server-resumed", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
    for name in ("server", "client-a", "client-b"):
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_hideout_crash_resume", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "basement_entered": False,
                "crashed_in_basement": False, "a10_entered_after_resume": False,
                "trapdoor_traversal_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = start_clients(supervisor, client_exe, run, port, environment)
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients)
        probes = [_Probe(client) for client in clients]

        # 1. Starter battle in A9: seeded victory; the sector stays loaded.
        evidence["starter_trigger"] = seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
        wait_until(guard, timeout, lambda: _secured_marker_sectors(server),
                   "the seeded A9 victory never secured the sector")

        # 2. Enrico's letter to Fatima, who leads the squad across A9 and A10 to
        # her hideout; the server takes it down (the NPC dialogue probe's steps).
        states = _states(probes, time.monotonic() + timeout, guard)
        if letter_holder(states[1]) and not letter_holder(states[0]):
            probes.reverse()
        talk_to_npc(probes, guard, server, FATIMA, timeout, evidence, from_afar=True)
        give_letter(probes, guard, timeout, evidence)
        follow_npc_once(probes, guard, server, FATIMA, timeout, evidence)
        clients = [probe.managed for probe in probes]
        probes, guard = follow_into_a10(probes, guard, server, clients, run / "server", timeout, evidence)
        probes, guard = follow_to_hideout(probes, guard, server, clients, timeout, evidence)
        evidence["basement_entered"] = True
        squad = mercs_in(server, HIDEOUT_ACCEPTED)
        before = parse_surfaces(log_text(server))
        if not before or surface_state(before[0]) != COVERED:
            raise SmokeFailure(f"A10 did not show stock's crate on the trapdoor tile before the hideout: {before}")
        evidence["surface_before"] = before[0]
        descent = checkpoint_record(run / "server-state")
        evidence["descent_checkpoint"] = descent["generation"]
        print(f"Squad of {squad} followed Fatima down to the basement; checkpoint {descent['generation']} taken on "
              f"the way.", flush=True)

        # 3. The server dies in the basement (SIGKILL, as a crash).
        ProcessSupervisor._request_stop(server, True)
        server.process.wait(timeout=30)
        server.close_log()
        for client in clients:
            halt(client)
        if checkpoint_record(run / "server-state")["generation"] != descent["generation"]:
            raise SmokeFailure("the killed server left a newer checkpoint than the descent's")
        evidence["crashed_in_basement"] = True

        # 4. Resume (no seed): the squad is on the map in A10; a player enters
        # A10 with stock's Tactical button under the map (S3e).
        port = free_loopback_port()
        server = supervisor.start("server-resumed", server_command(fixture, run / "server-state", port, "resume"),
                                  run / "server-resumed", dict(environment, JA2_COOP_ENTRY_TEST_MODE="plain-resume"))
        wait_for_marker(server, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{port}", timeout)
        clients = start_clients(supervisor, client_exe, run, port, environment)
        for client in clients:
            wait_for_marker(client, READY_MARKER, timeout)
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]
        initial = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2)
        leader = next(index for index, value in enumerate(initial["campaign"]) if value["local_leader"])
        follower = 1 - leader
        groups = paired_query(probes, "GROUPS", "groups", time.monotonic() + timeout, guard)
        evidence["groups_after_resume"] = groups[0]["groups"]
        if not [group for group in groups[0]["groups"] if (group["x"], group["y"], group["z"]) == (10, 1, 0)]:
            raise SmokeFailure(f"no player group on the map in A10 after the resume: {groups[0]['groups']}")
        deadline = time.monotonic() + timeout
        wait_ui(probes[follower], deadline, guard,
                lambda value: value["ready"] and value["enabled"] and value["decision"] == 0 and
                value["selected"] != [0, 0] and not value["action_pending"])
        counts = tactical_counts(server, clients)
        from full_engine_coop_installed_map_time import press_exit
        press_exit(probes[follower], guard, deadline, "tactical")
        wait_for_marker(server, "[dedicated] peaceful sector entered (10,1,0)", timeout)
        wait_tactical(server, clients, counts, timeout)
        probes = [_Probe(client) for client in clients]
        wait_until(guard, timeout, lambda: _secured_marker_sectors(server),
                   "A10 was not secured for peaceful play after the resume")
        wait_until(guard, timeout, lambda: parse_surfaces(log_text(server)),
                   "the resumed A10 never reported the hideout surface")
        after = parse_surfaces(log_text(server))[-1]
        evidence["surface_after_resume"] = after
        evidence["a10_entered_after_resume"] = True

        # 5. The trapdoor, before the surface check: a failing run then also
        # tells whether the crate left on the trapdoor tile blocks the way.
        try:
            take_trapdoor(probes, guard, server, clients, after["entry"], squad, timeout, evidence)
        except SmokeFailure as error:
            if surface_state(after) != OPENED:
                raise SmokeFailure(f"the resumed A10 lost the hideout's surface edits ({surface_state(after)}) and "
                                   f"the trapdoor could not be taken: {error}") from error
            raise
        if surface_state(after) != OPENED:
            raise SmokeFailure(f"the resumed A10 lost the hideout's surface edits: {surface_state(after)}")
        guard = qualification_guard(server, clients, planned_reconnects=2)
        print(f"Resumed after the crash: A10 has the crate on its final tile and the trapdoor at {after['entry']}; "
              f"the merc walked {evidence['trapdoor_walk']} onto it and the squad went down again.", flush=True)

        # 6. A stop in the basement returns to the map and saves cleanly.
        supervisor.stop(server, expected_exit=0, timeout_seconds=150)
        for client in clients:
            halt(client)
        evidence["passed"] = True
        print("PASS: Fatima led the squad down to Miguel's basement; the server was killed there and resumed from "
              "the descent's checkpoint, whose A10 has stock's crate moved off the trapdoor and the trapdoor shown; "
              "both clients saw the trapdoor and its click took the squad down again; the stop in the basement "
              "saved cleanly.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed hideout resume failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "hideout-resume-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
