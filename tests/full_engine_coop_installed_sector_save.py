#!/usr/bin/env python3
"""Installed save in the real time of a won sector, with players connected.

Two clients win the starter battle (seeded) and stay in the sector. A player
walks a merc, and the server saves by itself (--checkpoint-autosave-seconds=60
here, ten minutes by default) while both play on: nobody is reconnected, the
sector stays won and its clock runs. The server is then killed outright. A
resumed server (test host in read-only plain-resume mode) loads the sector as
it was saved: it is won again without a battle, both clients come back into it,
every merc stands where they stood with the same life, a move is applied, and
the players leave it for the map, which saves the campaign as ever.
Seeded victory only; queued Screen input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import time

from full_engine_coop_installed_battle_kill import kill
from full_engine_coop_installed_battle_resume import (
    RUN_ROOT_SOURCES, apply_one_move, halt_clients, prepare_run, start_clients,
)
from full_engine_coop_installed_campaign import checkpoint_record, qualification_guard
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    free_loopback_port, log_text, make_run_root, process_environment, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
RECONNECTING = "[co-op client] reconnecting to server;"
SAVED = re.compile(r"\[dedicated\] autosave committed at world minute (\d+); everybody plays on")
RESUMED = ("[dedicated] resumed a sector saved in real time", "[dedicated] restored battle adopted")
# The shortest interval the server takes.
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
    """The world minute of every save the server made by itself."""
    return [int(value) for value in SAVED.findall(text)]


def own_mercs(state):
    """{slot: (grid, life)} of the players' mercs in the sector: the others walk on after a save."""
    return {actor["slot"]: (actor["grid"], actor["life"]) for actor in state["actors"]
            if actor["active"] and actor["in_sector"] and actor["team"] == 0}


def standing_still(probes, guard, timeout):
    """Both clients' own mercs once they agree and nobody moved for two seconds."""
    deadline, last, since = time.monotonic() + timeout, None, time.monotonic()
    while time.monotonic() < deadline:
        views = [own_mercs(state) for state in _states(probes, deadline, guard)]
        if views[0] != views[1] or not views[0] or views[0] != last:
            last, since = views[0], time.monotonic()
        elif time.monotonic() - since >= 2:
            return last
        time.sleep(0.2)
    raise SmokeFailure(f"the mercs never stood still: {last}")


def wait_until(condition, timeout, what):
    deadline = time.monotonic() + timeout
    while not condition():
        if time.monotonic() > deadline:
            raise SmokeFailure(what)
        time.sleep(0.2)


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the sector save probe requires the test-only host")
    run = prepare_run(args.installed_data_root.resolve(strict=True), "ja2-coop-sector-save-",
                      ("server", "client-a", "client-b"))
    make_run_root(run / "server-resumed", *RUN_ROOT_SOURCES[str(run)])
    print(f"Installed sector save logs: {run}", flush=True)
    evidence = {"qualification_scope": "seeded_native_victory_real_time_save", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new") + [AUTOSAVE_OPTION],
                                  run / "server", dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = start_clients(supervisor, client_exe, run, port, environment)
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients)
        probes = [_Probe(client) for client in clients]
        seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
        wait_until(lambda: _secured_marker_sectors(server), timeout, "the seeded A9 victory never secured the sector")

        # 1. A player walks somebody, and the next save of the server's own has it.
        evidence["moved"] = apply_one_move(probes, guard, _states(probes, time.monotonic() + timeout, guard), timeout)
        if not evidence["moved"]:
            raise SmokeFailure("no move was applied in the won sector")
        stood = standing_still(probes, guard, timeout)
        before = len(autosaves(log_text(server)))
        wait_until(lambda: guard() or len(autosaves(log_text(server))) > before, AUTOSAVE_INTERVAL_SECONDS + 60,
                   "the server never saved the won sector by itself")
        evidence["autosave_minutes"] = autosaves(log_text(server))
        if any(RECONNECTING in log_text(client) for client in clients):
            raise SmokeFailure("the save reconnected a player")
        if standing_still(probes, guard, timeout) != stood:
            raise SmokeFailure("the mercs did not stay where they stood during the save")
        saved = checkpoint_record(run / "server-state")
        evidence["checkpoint"] = {"generation": saved["generation"], "world_loaded": saved["save_header"]["world_loaded"]}
        if not saved["save_header"]["world_loaded"]:
            raise SmokeFailure(f"the save does not hold the sector: {evidence['checkpoint']}")

        # 2. The server dies. The next one goes on in the sector.
        evidence["kill_exit"] = kill(server)
        halt_clients(clients)
        port = free_loopback_port()
        server = supervisor.start("server-resumed", server_command(fixture, run / "server-state", port, "resume"),
                                  run / "server-resumed", dict(environment, JA2_COOP_ENTRY_TEST_MODE="plain-resume"))
        wait_for_marker(server, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{port}", timeout)
        clients = start_clients(supervisor, client_exe, run, port, environment)
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        for marker in RESUMED:
            wait_for_marker(server, marker, timeout)
        wait_until(lambda: _secured_marker_sectors(server), timeout, "the resumed sector was not won again")
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]
        back = standing_still(probes, guard, timeout)
        evidence["mercs"] = {"saved": stood, "back": back}
        if back != stood:
            raise SmokeFailure(f"the mercs did not come back as they were saved: {evidence['mercs']}")
        evidence["moved_after"] = apply_one_move(probes, guard, _states(probes, time.monotonic() + timeout, guard), timeout)
        if not evidence["moved_after"]:
            raise SmokeFailure("no move was applied in the resumed sector")

        # 3. They leave it as they leave any won sector.
        evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)
        wait_count(server, CHECKPOINT_MARKER, 1, timeout)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: the server saved the won sector by itself at world minute {evidence['autosave_minutes'][-1]} and "
              f"nobody was reconnected; after its death the next one had the sector won, all {len(stood)} mercs where "
              f"they stood, took a move and let the players leave for the map.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed sector save failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "sector-save-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
