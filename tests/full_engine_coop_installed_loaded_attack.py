#!/usr/bin/env python3
"""Installed walls 3/3n: an army group comes for the sector the players are in.

Two clients win the starter battle (seeded) and stay in the won A9: the world is
loaded, nobody fights, the clock runs. The test host sends three soldiers from A8
into that same A9. Stock would stop the game there with its own boxes, which
nobody could answer: with militia next door the server stopped, without them it
froze. Now the arrival waits a game minute while the server takes everyone back
to the map; the leader runs time, and the attack is the ordinary battle there.

  --neighbours militia  six militia stand in B9: stock's question whether to call
                        them comes first, on both clients, and is answered YES.
  --neighbours none     nobody next door: the battle is prepared at once.

The players then go to the sector, win (seeded victory), return to the map, and
the stop's checkpoint must be clean.

Seeded fixture; queued Screen input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import (
    answer_reinforcements, apply_time, checkpoint_record, press_battle, qualification_guard, require_applied,
    wait_shared, wait_ui,
)
from full_engine_coop_installed_contracts import skip_scene
from full_engine_coop_installed_coordination import leader_of, records, wait_quiet
from full_engine_coop_installed_exit_grid import seed_victory, tactical_counts, wait_count, wait_players_turn, wait_tactical
from full_engine_coop_installed_movement import MovementFailure, _Probe, _actor, _states, _wait_move
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
MAP_RETURN_MARKER = "[dedicated] a campaign decision needs the map; returning to the strategic map"
SEEDED_MARKER = "[co-op entry test] loaded-sector attack seeded"
TIME_FIVE_MINUTES = 2
ACCEPT_REINFORCEMENTS = 18
BATTLE = 3
STAGE_PREPARED, STAGE_REINFORCEMENTS = 2, 3
SEEDED = re.compile(
    r"\[co-op entry test\] loaded-sector attack seeded: mode=(?P<mode>\w+); group=(?P<group>\d+); attackers=(?P<attackers>\d+); "
    r"militia_b9=(?P<militia>\d+); enemies_b9=(?P<enemies>\d+); arrival=(?P<arrival>\d+); minute=(?P<minute>\d+)")
WAITED = re.compile(
    r"\[dedicated\] battle arrival waits for the map: group=(?P<group>\d+); team=(?P<team>\d+); "
    r"sector=(?P<x>\d+),(?P<y>\d+),(?P<z>\d+); world=(?P<world_x>\d+),(?P<world_y>\d+),(?P<world_z>\d+); minute=(?P<minute>\d+)")
ASKED = re.compile(r"\[dedicated\] campaign arrival decision pending: id=(?P<id>\d+); kind=(?P<kind>[\w-]+);")
CALLED = re.compile(r"\[dedicated\] militia reinforcements called: id=(?P<id>\d+); sector=(?P<x>\d+),(?P<y>\d+); "
                    r"militia_before=(?P<before>\d+); militia_after=(?P<after>\d+); prepared=(?P<prepared>\d)")
WALK_TILES = 3
FAILURE_MARKERS = ("native dialog requires handling", "secured sector contested", "[dedicated] final co-op checkpoint failed",
                   "[dedicated] fatal game-loop exception", "co-op runtime failed")

def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--neighbours", choices=("militia", "none"), default="militia")
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def log_problems(neighbours, text):
    """What the server log says is wrong with the attack (empty when it holds)."""
    problems = [f"server log has {marker!r}" for marker in FAILURE_MARKERS if marker in text]
    seeded, waited, asked, called = (records(pattern, text) for pattern in (SEEDED, WAITED, ASKED, CALLED))
    if len(seeded) != 1:
        return problems + [f"expected one seeded attack, found {len(seeded)}"]
    seed = seeded[0]
    # Stock says this line when soldiers step into the loaded sector: right in the battle, wrong before the map.
    if "Enemy in sector!" in text[text.index(SEEDED_MARKER):].split(MAP_RETURN_MARKER)[0]:
        problems.append("the soldiers stepped into the sector the players were still in")
    militia = neighbours == "militia"
    if bool(seed["militia"]) != militia or seed["enemies"]:
        problems.append(f"the wrong people stand next door: {seed}")
    if len(waited) != 1:
        return problems + [f"expected one postponed arrival, found {len(waited)}"]
    wait = waited[0]
    if wait["group"] != seed["group"] or wait["team"] != 1:
        problems.append(f"another group was postponed: {wait}")
    if (wait["x"], wait["y"], wait["z"]) != (9, 1, 0) or (wait["world_x"], wait["world_y"], wait["world_z"]) != (9, 1, 0):
        problems.append(f"the attack was not on the loaded sector: {wait}")
    if wait["minute"] != seed["arrival"] + 1:
        problems.append(f"the arrival moved from minute {seed['arrival']} to {wait['minute']}, not one later")
    if [row["kind"] for row in asked] != ["battle"]:
        problems.append(f"expected one battle decision: {asked}")
    if text.count(MAP_RETURN_MARKER) != 1:
        problems.append(f"the players were sent to the map {text.count(MAP_RETURN_MARKER)} times")
    if militia and (len(called) != 1 or not called[0]["prepared"] or called[0]["after"] <= called[0]["before"]):
        problems.append(f"the militia next door did not come: {called}")
    if not militia and called:
        problems.append(f"militia came though nobody stood next door: {called}")
    return problems


def our_grids(state):
    """Where each of our living mercs stands, by identity."""
    assigned = {tuple(pair) if isinstance(pair, list) else (pair["slot"], pair["inc"]) for pair in state["assigned"]}
    return {f"{actor['slot']}:{actor['inc']}": actor["grid"] for actor in state["actors"]
            if (actor["slot"], actor["inc"]) in assigned}


def walk_away(probes, guard, timeout, sender=0, identity=None):
    """A player walks one merc (their first, unless named) a few tiles from where they stand, so that
    keeping a place and being put down anew are different tiles. Returns {merc: [from, to]}."""
    deadline = time.monotonic() + timeout
    states = _states(probes, deadline, guard)
    state = states[sender]
    columns = state["columns"]
    identity = tuple(identity or state["assigned"][0])
    start = _actor(state, identity)["grid"]
    taken = {actor["grid"] for actor in state["actors"]}
    for down, right in ((WALK_TILES, 0), (0, WALK_TILES), (-WALK_TILES, 0), (0, -WALK_TILES), (WALK_TILES, WALK_TILES),
                        (-WALK_TILES, -WALK_TILES), (WALK_TILES, -WALK_TILES), (-WALK_TILES, WALK_TILES)):
        target = start + down * columns + right
        if target in taken or not 0 <= target < columns * state["rows"]:
            continue
        for _ in range(2):  # once more after a stale (behind-the-view) refusal
            initial = _states(probes, deadline, guard)
            reply = probes[sender].receive(probes[sender].send("MOVE", *identity, target), "move", deadline, guard)
            if not reply.get("submitted"):
                time.sleep(0.5)
                continue
            try:
                outcome, _ = _wait_move(probes, guard, sender, reply["command"], identity, target, initial,
                                        min(deadline, time.monotonic() + 20))
            except MovementFailure:
                break
            if outcome == "applied":
                return {f"{identity[0]}:{identity[1]}": [start, target]}
            if outcome != "stale":
                break
    raise SmokeFailure(f"merc {identity} could not walk {WALK_TILES} tiles away from {start}")


def run_until_battle(probes, guard, timeout, evidence):
    """The leader runs the clock until both clients show the battle decision. A scene of stock's on the
    way is skipped as a player would."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        snapshot = wait_shared(probes, guard, timeout, lambda value: value["campaign"][0]["phase"] == 2)
        campaign = snapshot["campaign"][0]
        arrival = campaign["arrival"]
        if arrival["decision"] and arrival["stage"] in (STAGE_PREPARED, STAGE_REINFORCEMENTS):
            return snapshot
        if arrival["decision"]:
            time.sleep(0.2)
            continue
        if skip_scene(probes, guard, timeout, evidence) or not campaign["compression_active"]:
            apply_time(probes[leader_of(probes, guard, timeout)], TIME_FIVE_MINUTES, deadline, guard)
        time.sleep(0.3)
    raise SmokeFailure("the attack on A9 never became a battle on the map")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the loaded-attack probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    militia = args.neighbours == "militia"
    run = Path(tempfile.mkdtemp(prefix=f"ja2-coop-loaded-attack-{args.neighbours}-"))
    print(f"Installed loaded attack ({args.neighbours}) logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": f"army_enters_the_loaded_sector_{args.neighbours}", "neighbours": args.neighbours,
                "seeded_native_fixture": True, "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    server = None
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_LOADED_ATTACK="militia" if militia else "alone"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients, planned_reconnects=2)
        probes = [_Probe(client) for client in clients]

        def secure(sequence, previous):
            seed_victory(run / "server", wait_players_turn(probes, guard, timeout, evidence), sequence)
            deadline = time.monotonic() + timeout
            while not [value for value in _secured_marker_sectors(server) if value > previous]:
                guard()
                if time.monotonic() > deadline:
                    raise SmokeFailure("the seeded victory never secured the sector")
                time.sleep(0.2)

        # 1. The players stay in the won A9; the army comes for it.
        secure(1, 0)
        evidence["walked"] = walk_away(probes, guard, timeout)
        evidence["grids_before"] = [our_grids(state) for state in _states(probes, time.monotonic() + timeout, guard)]
        wait_for_marker(server, SEEDED_MARKER, timeout)
        [seeded] = records(SEEDED, log_text(server))
        evidence["seeded"] = seeded
        wait_for_marker(server, MAP_RETURN_MARKER, timeout)
        wait_count(server, CHECKPOINT_MARKER, 1, timeout)
        probes = [_Probe(client) for client in clients]
        back = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2)
        campaign = back["campaign"][0]
        evidence["back_on_the_map"] = campaign
        if campaign["compression_active"] or campaign["arrival"]["decision"] or campaign["world_seconds"] >= (seeded["arrival"] + 1) * 60:
            raise SmokeFailure(f"the map did not come up with the clock held before the attack: {campaign}")
        print("The army reached A9; everyone is back on the map with the clock held.", flush=True)

        # 2. The leader runs time: the attack is a battle on the map.
        asking = run_until_battle(probes, guard, timeout, evidence)
        follower = 1 - leader_of(probes, guard, timeout)
        arrival = asking["campaign"][0]["arrival"]
        evidence["asking"] = arrival
        if (arrival["kind"], arrival["x"], arrival["y"]) != (BATTLE, 9, 1) or \
                asking["campaign"][0]["world_seconds"] != (seeded["arrival"] + 1) * 60:
            raise SmokeFailure(f"the attack is not the battle of A9 at minute {seeded['arrival'] + 1}: {asking['campaign'][0]}")
        if arrival["stage"] != (STAGE_REINFORCEMENTS if militia else STAGE_PREPARED):
            raise SmokeFailure(f"the battle is at the wrong stage: {arrival}")
        decision = arrival["decision"]
        if militia:
            deadline = time.monotonic() + timeout
            ui = wait_ui(probes[follower], deadline, guard,
                         lambda value: value["ready"] and value["enabled"] and value["decision"] == decision)
            before = (ui["action_result"] or {}).get("request_id", 0)
            clicked = answer_reinforcements(probes[follower], ui, True, deadline, guard)
            evidence["question"] = {"text": clicked["box"]["text"], "answer": clicked["answer"], "point": clicked["point"]}
            answered = wait_ui(probes[follower], deadline, guard,
                               lambda value: not value["action_pending"] and value["action_result"] is not None and
                               value["action_result"]["request_id"] > before)
            require_applied(answered["action_result"], clicked["ui"], ACCEPT_REINFORCEMENTS, decision=decision)
            print("Both clients asked for the militia next door; the non-leader called them.", flush=True)
        prepared = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["arrival"]["decision"] == decision and
                               snapshot["campaign"][0]["arrival"]["stage"] == STAGE_PREPARED, asking)
        arrival = prepared["campaign"][0]["arrival"]
        evidence["battle"] = arrival
        if not arrival["native_enter"] or not arrival["involved"]:
            raise SmokeFailure(f"the battle of A9 cannot be entered: {arrival}")

        # 3. Go to the sector, win, and return to the map.
        previous = max(_secured_marker_sectors(server), default=0)
        counts = tactical_counts(server, clients)
        deadline = time.monotonic() + timeout
        entry = wait_ui(probes[follower], deadline, guard,
                        lambda value: value["ready"] and value["enabled"] and value["decision"] == decision)
        press_battle(probes[follower], entry, "go_to_sector", deadline, guard)
        wait_tactical(server, clients, counts, timeout)
        probes = [_Probe(client) for client in clients]
        states = _states(probes, time.monotonic() + timeout, guard)
        evidence["grids_in_battle"] = [our_grids(state) for state in states]
        if evidence["grids_in_battle"] != evidence["grids_before"]:
            raise SmokeFailure(f"the mercs do not stand where they stood: {evidence['grids_before']} -> {evidence['grids_in_battle']}")
        print("Both clients are in the battle of A9; every merc stands where they stood.", flush=True)
        checkpoints = log_text(server).count(CHECKPOINT_MARKER)
        secure(2, previous)
        evidence["second_return"] = return_from_secured_sector(probes, guard, server, timeout, previous=previous)
        wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
        probes = [_Probe(client) for client in clients]
        settled = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2 and
                              not snapshot["campaign"][0]["arrival"]["decision"])
        evidence["settled"] = settled["campaign"][0]
        wait_quiet(server, guard, timeout)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        final = checkpoint_record(run / "server-state")
        evidence["final_checkpoint"] = final
        if final["save_header"]["world_loaded"] or final["world_minutes"] < seeded["arrival"] + 1:
            raise SmokeFailure(f"the stop's checkpoint does not hold the finished campaign: {final}")
        problems = log_problems(args.neighbours, log_text(server))
        evidence["problems"] = problems
        if problems:
            raise SmokeFailure("; ".join(problems))
        evidence["passed"] = True
        print(f"PASS ({args.neighbours}): {seeded['attackers']} soldiers came for the loaded A9 at minute {seeded['arrival']}; "
              f"everyone went to the map, the battle came at minute {seeded['arrival'] + 1}"
              f"{' after the militia question' if militia else ''} and was entered and won.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = f"{type(error).__name__}: {error}"
        if server is not None:
            evidence["server_exit"] = server.process.poll()
            evidence["server_tail"] = log_text(server).splitlines()[-15:]
        print(f"Installed loaded attack ({args.neighbours}) failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "loaded-attack-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")
        print(f"evidence: {run / 'loaded-attack-evidence.json'}", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
