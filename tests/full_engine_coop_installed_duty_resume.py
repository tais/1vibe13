#!/usr/bin/env python3
"""Installed resume of an ordinary evening's save: mercs on an assignment.

Two clients win the starter battle (seeded) and return to the map. One merc
gets an assignment through stock's menu (Train > Practice) and the rest of the
squad is sent to B9 with stock's mouse plot; with --everybody all mercs get the
assignment and nobody travels. Both clients and the server stop, the server
saves the map, and it is started again with --campaign-action=resume. The
resumed server waits paused on the map with everybody as they were, both
clients come back, and the time leader runs the clock.

Before EstablishedUnprovenCold the resumed server ended with "starter campaign
state rejected: ineligible" and the campaign was over: an older server
executable is the negative control.

--earlier-build DIR plays the first evening with the fixture and client of an
older build from DIR: a campaign goes on after an upgrade. Where the installed
folders hold files the operating system puts there (.DS_Store), a build that
counted them as game files is recognized by its digest.

Seeded victory only; queued Screen input, not physical OS input or painted
pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_assign_menu import NATIVE, PRACTISE_BIT, TRAIN_SELF, member_of, train_by_menu
from full_engine_coop_installed_campaign import apply_time, checkpoint_record, qualification_guard, wait_shared
from full_engine_coop_installed_contracts import skip_scene
from full_engine_coop_installed_coordination import leader_of, on_the_road, send_squad, wait_quiet
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_map_travel import wait_map
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
A9 = [9, 1]
TIME_FIVE_MINUTES = 2
CLOCK_SECONDS = 10 * 60
OLDER_DIGEST = "[dedicated] this campaign was started in an older release that counted the computer's own hidden files"
RESUMED = re.compile(r"\[dedicated\] resumed paused on the map: mercs=(?P<mercs>\d+); in a squad=(?P<squad>\d+); "
                     r"ready=(?P<ready>\d+); travelling=(?P<travelling>\d+); on the way in=(?P<hires>\d+); "
                     r"dead=(?P<dead>\d+); captured=(?P<captured>\d+); other=(?P<other>\d+)")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--earlier-build", type=Path, help="folder with the fixture and client of the first evening")
    parser.add_argument("--everybody", action="store_true", help="give every merc the assignment; nobody travels")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def resumed_counts(text):
    """The counts the resumed server printed, or None."""
    found = RESUMED.search(text)
    return {key: int(value) for key, value in found.groupdict().items()} if found else None


def expected_counts(mercs, on_duty):
    """What that line must say: the mercs not on duty are the squad on the road."""
    away = mercs - on_duty
    return {"mercs": mercs, "squad": away, "ready": 0, "travelling": away, "hires": 0, "dead": 0, "captured": 0, "other": 0}


def assignments(probes, guard, timeout):
    """{slot: native assignment} of the team list, once both clients agree."""
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        last = [{member["actor"][0]: member["assignment"] for member in
                 wait_map(probe, guard, deadline, A9, lambda v: v["team"]["shown"] and v["team"]["count"] > 0,
                          "the team list")["team"]["members"]} for probe in probes]
        if last[0] == last[1]:
            return last[0]
        time.sleep(0.2)
    raise SmokeFailure(f"the clients' lists never agreed: {last}")


def squad_without(groups, on_duty):
    """The one group none of the `on_duty` mercs is in, or None: stock keeps a merc on an assignment in a group of
    their own."""
    slots = {actor[0] for actor in on_duty}
    found = [[group["slot"], group["inc"]] for group in groups
             if group["members"] and not slots & {member["slot"] for member in group["members"]}]
    return found[0] if len(found) == 1 else None


def wait_shared_squad(probes, guard, timeout, on_duty):
    snapshot = wait_shared(probes, guard, timeout,
                           lambda value: squad_without(value["groups"][0]["groups"], on_duty) is not None)
    return squad_without(snapshot["groups"][0]["groups"], on_duty)


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the duty resume probe requires the test-only host")
    before_fixture, before_client = (args.earlier_build.resolve(strict=True) / path.name for path in (fixture, client_exe)) \
        if args.earlier_build else (fixture, client_exe)
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    variant = "everybody" if args.everybody else "road"
    run = Path(tempfile.mkdtemp(prefix=f"ja2-coop-duty-resume-{variant}-"))
    print(f"Installed duty resume ({variant}) logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": f"resume_with_mercs_on_an_assignment_{variant}", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(before_fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(before_client, run / f"{name}-state", port), run / name,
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

        # 1. The assignment(s), and the squad's trip.
        listed = wait_map(probes[0], guard, time.monotonic() + timeout, A9, lambda v: v["shown"] and v["team"]["shown"] and
                          v["team"]["count"] > 0 and all("assign_menu" in m for m in v["team"]["members"]), "the list")["team"]
        able = [actor for actor in listed["order"] if member_of(listed, actor)["assign_menu"] & PRACTISE_BIT and
                member_of(listed, actor)["trainable"]]
        chosen = able if args.everybody else able[:1]
        if not chosen or (args.everybody and len(able) != listed["count"]):
            raise SmokeFailure(f"not enough mercs may practise: {able} of {listed['order']}")
        evidence["trained"] = [train_by_menu(probes, guard, timeout, actor, False)["actor"] for actor in chosen]
        if not args.everybody:
            identity = wait_shared_squad(probes, guard, timeout, chosen)
            evidence["order"] = send_squad(probes, 0, identity, timeout, guard)
            wait_shared(probes, guard, timeout, on_the_road(identity))
        before = assignments(probes, guard, timeout)
        if sum(value == NATIVE[TRAIN_SELF] for value in before.values()) != len(chosen):
            raise SmokeFailure(f"the lists do not show {len(chosen)} merc(s) practising: {before}")

        # 2. The evening's stop, and the next day's start.
        wait_quiet(server, guard, timeout)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        held = checkpoint_record(run / "server-state")
        if held["save_header"]["world_loaded"]:
            raise SmokeFailure(f"the stop saved a loaded sector: {held}")
        port = free_loopback_port()
        server = supervisor.start("server-resumed", server_command(fixture, run / "server-state", port, "resume"),
                                  run / "server", dict(environment, JA2_COOP_ENTRY_TEST_MODE="plain-resume"))
        wait_for_marker(server, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{port}", timeout)
        evidence["resumed"] = resumed_counts(log_text(server))
        evidence["older_digest"] = OLDER_DIGEST in log_text(server)
        if evidence["resumed"] != expected_counts(len(before), len(chosen)):
            raise SmokeFailure(f"the resumed server counted {evidence['resumed']}, not {len(chosen)} of {len(before)} on duty")
        clients = [supervisor.start(f"{name}-resumed", client_command(client_exe, run / f"{name}-state", port),
                                    run / name, environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER)], timeout)
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]
        after = assignments(probes, guard, timeout)
        if after != before:
            raise SmokeFailure(f"the assignments changed over the resume: {before} -> {after}")

        # 3. The campaign goes on: the leader runs the clock.
        leader = leader_of(probes, guard, timeout)
        start = wait_shared(probes, guard, timeout, lambda value: True)["campaign"][0]["world_seconds"]
        deadline = time.monotonic() + timeout
        while True:
            now = wait_shared(probes, guard, timeout, lambda value: True)["campaign"][0]
            if now["world_seconds"] >= start + CLOCK_SECONDS:
                break
            if time.monotonic() > deadline:
                raise SmokeFailure(f"the clock did not run on after the resume: {start} -> {now}")
            if not skip_scene(probes, guard, timeout, evidence) and not now["compression_active"]:
                apply_time(probes[leader], TIME_FIVE_MINUTES, deadline, guard)
            time.sleep(0.2)
        evidence["clock"] = [start, now["world_seconds"]]
        evidence["assignments"] = after
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        if args.earlier_build and not evidence["older_digest"]:
            print("Note: both builds made the same digest of the game files.", flush=True)
        evidence["passed"] = True
        print(f"PASS: the save with {len(chosen)} of {len(before)} mercs on an assignment"
              f"{'' if args.everybody else ' and the others on the road'} resumed paused on the map; both clients came back to "
              f"the same assignments and the clock ran on {(now['world_seconds'] - start) // 60} minutes.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed duty resume failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "duty-resume-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
