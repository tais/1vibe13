#!/usr/bin/env python3
"""Installed battle stop and resume (Phase 8.5/8.6).

Two clients join the untouched starter battle. Once both show turn-based
combat on the player's turn, the server is stopped (SIGTERM). It keeps the
battle running until the native policy reports a quiet player turn, saves the
loaded battle as the campaign checkpoint and exits cleanly. A resumed server
(test host in read-only plain-resume mode) loads that battle and adopts it as
is; both clients come back (same identities) and see every actor where it was,
with the same life, and a player's move is applied in the restored battle.
--pending-hire: the test host first hires an AIM merc during the battle who
lands a day later, so the battle is saved with a merc still on the way.
--own-mercs: first one player gives a merc to the other with Alt+J, which makes
a split of one to three that no fresh deal ever makes. The resumed server must
give every player exactly the mercs they had (7.3), and neither its log nor its
save may hold a player's key.
Queued controller input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import checkpoint_record, qualification_guard
from full_engine_coop_installed_movement import _Probe, _states, _candidate_moves
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_secured_stop import halt
from full_engine_coop_installed_stable_ownership import wait_ownership

ROOT = Path(__file__).resolve().parents[1]
STOP_MARKERS = ("[dedicated] stop requested in a battle; waiting for a quiet player turn to save it",
                "[dedicated] battle stop: quiet player turn reached; saving the battle",
                "[dedicated] battle checkpoint committed in sector")
RESUME_MARKERS = ("[dedicated] resumed a saved battle in sector", "[dedicated] restored battle adopted",
                  "[dedicated] co-op tactical encounter playable")
OWNERS_MARKER = "[dedicated] the save knows 2 player(s); 4 of 4 merc(s) wait for the player who led them"
KEY_FILE, KEY_RECORD_SIZE, KEY_OFFSET, KEY_SIZE = "client-player-key.bin", 104, 40, 32
PENDING_HIRE_MARKER = "[co-op entry test] aim landing hired: path=battle-pending;"
FAILED = ("[dedicated] final co-op checkpoint failed:", "[dedicated] co-op runtime failed:",
          "[dedicated] battle stop: no quiet player turn in time")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=600)
    parser.add_argument("--pending-hire", action="store_true",
                        help="stop the battle with a hired merc still on the way")
    parser.add_argument("--own-mercs", action="store_true",
                        help="hand a merc over first; everybody must get their own mercs back")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 1800:
        parser.error("timeout must be 1..1800 seconds")
    return args


def battle_view(state):
    """{slot: (grid, life)} for the in-sector actors a client sees."""
    return {actor["slot"]: (actor["grid"], actor["life"]) for actor in state["actors"]
            if actor["active"] and actor["in_sector"]}


def owners_by_slot(owners):
    """{slot: client index}: a resumed server gives the same merc a new incarnation."""
    return {actor[0]: owner for actor, owner in owners.items()}


def player_key(state_folder):
    """The secret key in a client's own folder."""
    records = sorted(state_folder.rglob(KEY_FILE))
    if len(records) != 1:
        raise SmokeFailure(f"{state_folder} holds {len(records)} player keys, not one")
    record = records[0].read_bytes()
    if len(record) != KEY_RECORD_SIZE or record[:4] != b"J2PK":
        raise SmokeFailure(f"{records[0]} is not a player key record")
    return record[KEY_OFFSET:KEY_OFFSET + KEY_SIZE]


def files_with_key(folder, key):
    """The files below `folder` that give the key away, as bytes or as hex."""
    return sorted(str(path) for path in folder.rglob("*") if path.is_file() and not path.is_symlink() and
                  (key in (data := path.read_bytes()) or key.hex().encode() in data.lower()))


def hand_one_over(server, clients, timeout):
    """Client A gives one of their two mercs to client B; whose merc is whose then, by slot."""
    # Those probes build on this module.
    from full_engine_coop_installed_cursor import click
    from full_engine_coop_installed_hand_over import HANDED_MARKER, KEY_ARM, press, wait_ui
    from full_engine_coop_installed_map_time import middle
    guard = qualification_guard(server, clients)
    probes = [_Probe(client) for client in clients]
    deadline = time.monotonic() + timeout
    before = wait_ownership(probes, guard, deadline, lambda owners: sorted(owners.values()) == [0, 0, 1, 1])
    ui = wait_ui(probes[0], deadline, guard,
                 lambda value: value["enabled"] and before.get(tuple(value["selected"])) == 0)
    merc = tuple(ui["selected"])
    press(probes[0], ui, KEY_ARM, deadline, guard)
    box = wait_ui(probes[0], deadline, guard,
                  lambda value: tuple(value["armed"]) == merc and value["box"]["shown"])["box"]
    click(probes[0], guard, deadline, *middle(box["button"]), "LEFT")
    wait_for_marker(server, HANDED_MARKER.format(*merc), timeout)
    return owners_by_slot(wait_ownership(probes, guard, deadline, lambda owners: owners.get(merc) == 1))


def ordered(text, markers):
    position = 0
    for marker in markers:
        position = text.find(marker, position)
        if position < 0:
            return False
    return True


def start_clients(supervisor, client_exe, run, port, environment):
    return [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                             environment, driven=True) for name in ("client-a", "client-b")]


def halt_clients(clients):
    for client in clients:
        halt(client)


def wait_for_player_turn(clients, server, timeout, planned_reconnects=0):
    """Both clients' states once each shows the player's turn of turn-based combat."""
    guard = qualification_guard(server, clients, planned_reconnects=planned_reconnects)
    probes = [_Probe(client) for client in clients]
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        states = _states(probes, deadline, guard)
        if all(state["in_combat"] and state["team"] == 0 for state in states):
            return probes, guard, states
        time.sleep(0.5)
    raise SmokeFailure("the battle never reached a player turn of turn-based combat")


def start_new_battle(supervisor, fixture, client_exe, run, environment, timeout, server_environment=None):
    """A new campaign and both clients in the untouched starter battle, at a player turn."""
    port = free_loopback_port()
    server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                              dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory", **(server_environment or {})))
    wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
    clients = start_clients(supervisor, client_exe, run, port, environment)
    wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                      (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                      (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
    probes, guard, states = wait_for_player_turn(clients, server, timeout)
    return server, clients, states


def stop_and_save_battle(supervisor, server, clients, run):
    """SIGTERM in the battle: a quiet player turn, a newer checkpoint with the world loaded, exit 0."""
    before = checkpoint_record(run / "server-state")
    supervisor.stop(server, expected_exit=0, timeout_seconds=240)
    text = log_text(server)
    if not ordered(text, STOP_MARKERS) or any(marker in text for marker in FAILED):
        raise SmokeFailure("the battle stop did not save the battle cleanly")
    halt_clients(clients)
    final = checkpoint_record(run / "server-state")
    checkpoint = {"before": before["generation"], "after": final["generation"],
                  "world_loaded": final["save_header"]["world_loaded"]}
    if final["generation"] <= before["generation"] or not final["save_header"]["world_loaded"]:
        raise SmokeFailure(f"no newer battle checkpoint: {checkpoint}")
    print(f"Battle saved: checkpoint {final['generation']} with the world loaded.", flush=True)
    return checkpoint


def resume_battle(supervisor, fixture, client_exe, run, environment, timeout, name, saved):
    """A resumed server adopts the saved battle; both clients see every actor where it was."""
    port = free_loopback_port()
    if not (run / name).exists():
        make_run_root(run / name, *RUN_ROOT_SOURCES[str(run)])
    server = supervisor.start(name, server_command(fixture, run / "server-state", port, "resume"), run / name,
                              dict(environment, JA2_COOP_ENTRY_TEST_MODE="plain-resume"))
    wait_for_marker(server, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{port}", timeout)
    clients = start_clients(supervisor, client_exe, run, port, environment)
    wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER),
                      (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                      (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
    for marker in RESUME_MARKERS:
        wait_for_marker(server, marker, timeout)
    guard = qualification_guard(server, clients, planned_reconnects=1)
    probes = [_Probe(client) for client in clients]
    deadline = time.monotonic() + timeout
    views = None
    while time.monotonic() < deadline:
        states = _states(probes, deadline, guard)
        views = [battle_view(state) for state in states]
        if views[0] == views[1] and all(views[0].get(slot) == value for slot, value in saved.items() if value[1] > 0):
            return server, clients, probes, guard, states, views[0]
        time.sleep(0.5)
    raise SmokeFailure(f"the restored battle does not match the saved one: {saved} vs {views}")


def apply_one_move(probes, guard, states, timeout):
    """The first candidate move any owner can make that the server applies."""
    deadline = time.monotonic() + timeout
    for owner, state in enumerate(states):
        for identity, target in _candidate_moves(state):
            reply = probes[owner].receive(probes[owner].send("MOVE", *identity, target), ("move", "error"),
                                          deadline, guard)
            if reply.get("kind") != "move" or not reply.get("submitted"):
                continue
            receipt = {}
            while time.monotonic() < deadline:
                receipt = _states(probes, deadline, guard)[owner].get("receipt") or {}
                if receipt.get("command") == reply["command"] and receipt.get("status") in (2, 3, 4, 5):
                    break
                time.sleep(0.1)
            if receipt.get("status") == 3:
                return {"owner": owner, "merc": list(identity), "target": target}
    return None


# Per-run sources for extra run roots (a resumed server needs its own launch root).
RUN_ROOT_SOURCES = {}


def prepare_run(installed, prefix, names):
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix=prefix))
    RUN_ROOT_SOURCES[str(run)] = (ja2_ini, configuration, roots)
    for name in names:
        make_run_root(run / name, ja2_ini, configuration, roots)
    for name in ("server", "client-a", "client-b"):
        make_private_directory(run / f"{name}-state")
    return run


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("battle resume probe requires the test-only host")
    run = prepare_run(args.installed_data_root.resolve(strict=True), "ja2-coop-battle-resume-",
                      ("server", "server-resumed", "client-a", "client-b"))
    print(f"Installed battle resume logs: {run}", flush=True)
    evidence = {"qualification_scope": "starter_battle_stop_and_resume", "seeded_native_fixture": False,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        server, clients, states = start_new_battle(
            supervisor, fixture, client_exe, run, environment, timeout,
            {"JA2_COOP_ENTRY_AIM_LANDING": "battle-pending"} if args.pending_hire else None)
        if args.pending_hire:
            evidence["qualification_scope"] = "starter_battle_stop_and_resume_with_pending_hire"
            wait_for_marker(server, PENDING_HIRE_MARKER, timeout)
            evidence["pending_hire"] = next(line for line in log_text(server).splitlines()
                                            if PENDING_HIRE_MARKER in line)
            print(f"Pending hire: {evidence['pending_hire']}", flush=True)
        if args.own_mercs:
            evidence["owners"] = hand_one_over(server, clients, timeout)
            print(f"Handed over: {evidence['owners']}", flush=True)
        saved = battle_view(states[0])
        evidence["checkpoint"] = stop_and_save_battle(supervisor, server, clients, run)
        server, clients, probes, guard, states, restored = resume_battle(
            supervisor, fixture, client_exe, run, environment, timeout, "server-resumed", saved)
        evidence["saved_view"] = saved
        evidence["restored_view"] = restored
        if args.own_mercs:
            wait_for_marker(server, OWNERS_MARKER, timeout)
            wait_ownership(probes, guard, time.monotonic() + timeout, lambda owners: len(owners) == 4)
            time.sleep(3)  # A deal that still moves shows itself.
            evidence["owners_after"] = owners_by_slot(
                wait_ownership(probes, guard, time.monotonic() + timeout, lambda owners: len(owners) == 4))
            if evidence["owners_after"] != evidence["owners"]:
                raise SmokeFailure(f"the mercs changed hands over the resume: {evidence['owners']} -> "
                                   f"{evidence['owners_after']}")
            keys = [player_key(run / f"{name}-state") for name in ("client-a", "client-b")]
            leaks = [path for key in keys for folder in ("server", "server-resumed", "server-state")
                     for path in files_with_key(run / folder, key)]
            leaks += [managed.name for key in keys for managed in (server, *clients) if key.hex() in log_text(managed).lower()]
            if keys[0] == keys[1] or leaks:
                raise SmokeFailure(f"the players' keys are not their own secret: {leaks}")
        moved = apply_one_move(probes, guard, states, timeout)
        evidence["moved"] = moved
        if not moved:
            raise SmokeFailure("no move was applied in the restored battle")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: the battle was saved at a quiet player turn and resumed as is; both clients see every actor "
              f"where it was, and a move was applied ({moved})."
              f"{' Everybody got their own mercs back.' if args.own_mercs else ''}", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed battle resume failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "battle-resume-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
