#!/usr/bin/env python3
"""Installed: a squad of ours walks into the sector the other squad plays in.

Two clients win the starter battle (seeded) and return to the map, where the test
host splits the A9 squad. The players send one squad to the emptied B9 and back
(stock's mouse plot), and one of them takes everyone into the won A9 with stock's
Tactical button while that squad is on the road. The host cuts its walk short.
Stock puts the arriving mercs straight into the loaded sector: both clients must
show them at the same tiles, nobody may be sent back to the map, and their owner
must be able to walk them.

Seeded fixture; queued Screen input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_aim_landing import ENTERED_MARKER, enter_a9
from full_engine_coop_installed_campaign import (
    apply_time, checkpoint_record, group_with_id, may_order, order_travel, qualification_guard, wait_shared, wait_ui,
)
from full_engine_coop_installed_contracts import skip_scene
from full_engine_coop_installed_coordination import choose_squad, leader_of, on_the_road, records, wait_quiet
from full_engine_coop_installed_exit_grid import seed_victory, tactical_counts, wait_count, wait_tactical
from full_engine_coop_installed_loaded_attack import MAP_RETURN_MARKER, walk_away
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
TIME_PAUSE, TIME_SIXTY_MINUTES = 1, 4
SEEDED = re.compile(
    r"\[co-op entry test\] joining squad seeded: staying=(?P<staying>\d+):(?P<staying_inc>\d+) \((?P<staying_mercs>\d+) mercs\); "
    r"walking=(?P<walking>\d+):(?P<walking_inc>\d+) \((?P<walking_mercs>\d+) mercs\); minute=(?P<minute>\d+)")
NEARS = re.compile(r"\[co-op entry test\] joining squad nears A9: group=(?P<group>\d+):(?P<inc>\d+); arrival=(?P<arrival>\d+); "
                   r"minute=(?P<minute>\d+)")
FAILURE_MARKERS = ("native dialog requires handling", MAP_RETURN_MARKER, "[dedicated] final co-op checkpoint failed",
                   "[dedicated] fatal game-loop exception", "co-op runtime failed")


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


def joined(states, members):
    """Where both clients show every merc of the arriving squad, or None while one is missing or they
    disagree: {merc: [tile, life]}."""
    views = []
    for state in states:
        actors = {(actor["slot"], actor["inc"]): actor for actor in state.get("actors", [])}
        if not state.get("ready") or any(tuple(member) not in actors or not actors[tuple(member)].get("pose") for member in members):
            return None
        views.append({f"{slot}:{inc}": [actors[(slot, inc)]["grid"], actors[(slot, inc)]["life"]] for slot, inc in members})
    return views[0] if views and all(view == views[0] for view in views) else None


def owner_of(states, member):
    """Which client commands a merc; exactly one must."""
    owners = [index for index, state in enumerate(states) if list(member) in [list(pair) for pair in state["assigned"]]]
    if len(owners) != 1:
        raise SmokeFailure(f"merc {member} has {len(owners)} owners among the clients")
    return owners[0]


def walk_there(probes, guard, identity, source, target, timeout, evidence):
    """The non-leader orders squad `identity` from `source` to `target`, or the leader when all its mercs are theirs."""
    deadline = time.monotonic() + timeout
    follower = may_order(probes, identity, 1 - leader_of(probes, guard, timeout), deadline, guard)
    chosen = choose_squad(probes[follower], identity, deadline, guard)
    ui = wait_ui(probes[follower], deadline, guard, lambda value: value["ready"] and value["enabled"] and
                 value["selected"] == identity and not value["action_pending"] and not value["time_pending"] and
                 not value["decision"])
    order = order_travel(probes[follower], ui or chosen, source, target, deadline, guard)[0]
    evidence.setdefault("orders", []).append(order)
    return wait_shared(probes, guard, timeout, on_the_road(identity))


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the joining-squad probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-squad-joins-"))
    print(f"Installed squad joins logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "our_squad_walks_into_the_loaded_sector", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    server = None
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory", JA2_COOP_ENTRY_JOINING_SQUAD="1"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients, planned_reconnects=2)
        probes = [_Probe(client) for client in clients]
        seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
        deadline = time.monotonic() + timeout
        while not _secured_marker_sectors(server):
            guard()
            if time.monotonic() > deadline:
                raise SmokeFailure("the seeded A9 victory never secured the sector")
            time.sleep(0.2)
        evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)
        wait_count(server, CHECKPOINT_MARKER, 1, timeout)
        wait_for_marker(server, "[co-op entry test] joining squad seeded", timeout)
        probes = [_Probe(client) for client in clients]
        [seeded] = records(SEEDED, log_text(server))
        evidence["seeded"] = seeded
        staying, walking = [seeded["staying"], seeded["staying_inc"]], [seeded["walking"], seeded["walking_inc"]]
        split = wait_shared(probes, guard, timeout, lambda snapshot: len(snapshot["groups"][0]["groups"]) >= 2)
        members = [[member["slot"], member["inc"]] for member in group_with_id(split, walking)["members"]]

        # 1. One squad goes to B9 and turns back.
        walk_there(probes, guard, walking, [9, 1], [9, 2], timeout, evidence)
        leader = leader_of(probes, guard, timeout)
        apply_time(probes[leader], TIME_SIXTY_MINUTES, time.monotonic() + timeout, guard)
        wait_shared(probes, guard, timeout, lambda snapshot: not on_the_road(walking)(snapshot))
        skip_scene(probes, guard, timeout, evidence)
        if wait_shared(probes, guard, timeout, lambda snapshot: True)["campaign"][0]["compression_active"]:
            apply_time(probes[leader], TIME_PAUSE, time.monotonic() + timeout, guard)
        walk_there(probes, guard, walking, [9, 2], [9, 1], timeout, evidence)
        print("One squad is on its way back to A9.", flush=True)

        # 2. Everyone goes into the won A9; the squad arrives there.
        counts = tactical_counts(server, clients)
        choose_squad(probes[1 - leader], staying, time.monotonic() + timeout, guard)
        enter_a9(probes, guard, server, timeout, evidence)
        wait_tactical(server, clients, counts, timeout)
        probes = [_Probe(client) for client in clients]
        wait_for_marker(server, "[co-op entry test] joining squad nears A9", timeout)
        evidence["nears"] = records(NEARS, log_text(server))[0]
        before = _states(probes, time.monotonic() + timeout, guard)
        if any(joined([state], members[:1]) for state in before):
            raise SmokeFailure("the walking squad is already in A9 before it arrives")
        deadline = time.monotonic() + timeout
        places = None
        while time.monotonic() < deadline and not places:
            guard()
            states = _states(probes, deadline, guard)
            places = joined(states, members)
            time.sleep(0.2)
        if not places:
            raise SmokeFailure("both clients never showed the whole arriving squad at the same tiles")
        evidence["joined"] = places
        evidence["assigned"] = [state["assigned"] for state in states]
        print(f"The squad walked into the loaded A9; both clients show it: {places}.", flush=True)

        # 3. Their owner walks one of them, and everyone returns to the map.
        wait_quiet(server, guard, timeout)
        owner = owner_of(states, members[0])
        evidence["walked"] = walk_away(probes, guard, timeout, owner, members[0])
        if log_text(server).count(ENTERED_MARKER) != 1:
            raise SmokeFailure("A9 was entered more than once")
        previous = max(_secured_marker_sectors(server), default=0) - 1
        checkpoints = log_text(server).count(CHECKPOINT_MARKER)
        evidence["second_return"] = return_from_secured_sector(probes, guard, server, timeout, previous=previous)
        wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
        probes = [_Probe(client) for client in clients]
        settled = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2 and all(
            (group["x"], group["y"], group["between"]) == (9, 1, False)
            for group in (group_with_id(snapshot, identity) for identity in (staying, walking))))
        evidence["settled"] = settled["groups"][0]
        wait_quiet(server, guard, timeout)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["final_checkpoint"] = checkpoint_record(run / "server-state")
        problems = [f"server log has {marker!r}" for marker in FAILURE_MARKERS if marker in log_text(server)]
        evidence["problems"] = problems
        if problems:
            raise SmokeFailure("; ".join(problems))
        evidence["passed"] = True
        print(f"PASS: a squad of {seeded['walking_mercs']} walked into the loaded A9 at minute {evidence['nears']['arrival']}; "
              "both clients showed them at the same tiles, nobody was sent to the map, and their owner walked one.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = f"{type(error).__name__}: {error}"
        if server is not None:
            evidence["server_exit"] = server.process.poll()
            evidence["server_tail"] = log_text(server).splitlines()[-15:]
        print(f"Installed squad joins failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "squad-joins-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")
        print(f"evidence: {run / 'squad-joins-evidence.json'}", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
