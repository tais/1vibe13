#!/usr/bin/env python3
"""Installed exit-grid (stairs) traversal with stock's "Exiting Sector" menu.

Two clients win the starter battle in A9 (seeded) and play stock's way into
Miguel's basement under A10 (stock A10 has no surface exit grid): Enrico's
letter to Fatima, who leads the squad across A9 and A10 to her hideout, where
Miguel reads the letter. Nobody is recruited: Ira's recruitment would send the
squad up by her own NPC record (NPC_ACTION_LEAVE_HIDEOUT). Then the basement's
exit up to A10 is taken as stock does: with the mouse on the exit tile the
cursor is the exit cursor, the click opens the menu (Cancel first closes it
with nothing sent), and the menu's OK, the merc standing elsewhere, walks the
merc onto the tile and takes the exit for the squad on arrival (11.26). The
server must relocate the squad to (10,1,0) and enter it peacefully. A10, loaded
again, must still hold the hideout trapdoor GOTO_HIDEOUT added (its map temp
file survives the sector saves), and both clients must see it through the
server's live exit-grid table, which their map file lacks: the trapdoor's
click and OK take the squad down again. Then the squad returns and the
shipping host resumes cold.

Seeded victories only (enemy incapacitation); queued Screen input, not physical
OS input or painted pixels.
"""
import argparse
import json
import os
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_battle_windows import place_squads
from full_engine_coop_installed_campaign import (
    apply_time, group_with_id, order_travel, paired_query, press_battle, qualification_guard, wait_shared, wait_ui,
)
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import (
    GO_TO_SECTOR, RETURNING_MARKER, _input, _secured_marker_sectors, _ui, press_exit_ok, return_from_secured_sector,
    wait_exit_menu,
)
from full_engine_coop_installed_turns import _candidate as turn_candidate
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
EXIT_MARKER = "[co-op entry test] exit-grid source="
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
MIGUEL = 57


def open_exit_menu(probe, guard, deadline, grid, taken_already):
    """Stock's exit arrows: the camera on the exit tile and the mouse on it
    show the exit cursor; one click opens stock's "Exiting Sector" menu for
    that tile (`taken_already()` proves it alone takes nothing). Returns the
    clicked point and the Screen view with the menu."""
    # Imported here: the cursor probe's module imports this one's neighbours.
    from full_engine_coop_installed_cursor import EXIT_GRID, click, mouse_at, wait_cursor
    reply = probe.receive(probe.send("CENTER", grid), ("center", "error"), deadline, guard)
    if reply.get("kind") != "center" or not reply.get("centred"):
        raise SmokeFailure(f"the camera could not be put on the exit tile: {reply}")
    point = None
    until = min(deadline, time.monotonic() + 15)
    while time.monotonic() < until and point is None:
        reply = probe.receive(probe.send("GRID_POINT", grid), ("grid_point", "error"), deadline, guard)
        point = tuple(reply["point"]) if reply.get("found") else None
        time.sleep(0.2)
    if point is None:
        raise SmokeFailure(f"the exit tile {grid} never showed on the map view")
    mouse_at(probe, guard, deadline, *point)
    wait_cursor(probe, guard, deadline, EXIT_GRID)
    click(probe, guard, deadline, *point, "LEFT")
    menu = wait_exit_menu(probe, guard, deadline, lambda ui: ui["exit_armed"] and ui["exit_tile"] == grid,
                          GO_TO_SECTOR, taken_already)
    if taken_already():
        raise SmokeFailure("opening the exit menu alone must not take the exit grid")
    return point, menu


def click_exit(probe, guard, deadline, grid, taken_already, walk=False):
    """Opens stock's exit menu on the exit tile (open_exit_menu) and clicks
    its OK, which takes the exit for the squad. With `walk` the selected merc
    stands elsewhere, so the OK walks the merc onto the tile first and the
    exit waits for the merc. Returns the clicked point."""
    point, menu = open_exit_menu(probe, guard, deadline, grid, taken_already)
    press_exit_ok(probe, guard, deadline, menu)
    if walk:
        # The OK closes the menu and the merc walks; the exit waits for the merc.
        until = min(deadline, time.monotonic() + 15)
        while time.monotonic() < until:
            ui = _ui(probe, deadline, guard)
            if ui.get("ready") is True and ui["exit_walking"] and not ui["menu"]["shown"]:
                break
            if taken_already():
                raise SmokeFailure("the exit was taken before the merc walked onto the tile")
            time.sleep(0.05)
        else:
            raise SmokeFailure("the menu's OK did not walk the merc to the exit tile")
    return point


def check_walk(trace, source):
    """The merc's tiles from before the menu's OK to the server's acceptance
    of the exit: the walk starts elsewhere and its last tile before the
    acceptance is the exit tile. Returns a failure text, or None."""
    if len(trace) < 2:
        return f"the merc's walk onto the exit tile was not seen: {trace}"
    if trace[0] == source:
        return f"the merc already stood on the exit tile {source}"
    if trace[-1] != source:
        return f"the exit was taken with the merc on {trace[-1]}, not on the exit tile {source}"
    return None


def trace_walk(probe, guard, server, identity, start, accepted, refused, timeout):
    """The merc's tiles, from `start`, until the server accepts the exit
    (`accepted` in its log); `refused` in the log fails at once. A sample
    read once the acceptance is logged is dropped: it may already be the
    squad's next world."""
    trace, deadline = [start], time.monotonic() + timeout
    while time.monotonic() < deadline:
        if accepted in log_text(server):
            return trace
        if refused in log_text(server):
            raise SmokeFailure(f"'{refused}' came first; the menu's exit was not the one taken")
        actor = actor_of(_states([probe], deadline, guard)[0], identity)
        if accepted in log_text(server):
            return trace
        if actor is not None and trace[-1] != actor["grid"]:
            trace.append(actor["grid"])
        time.sleep(0.1)
    raise SmokeFailure(f"the server never accepted the exit after the merc's walk: {trace}")


def mercs_in(server, marker):
    """The merc count of the first `marker` line ("... with N mercs")."""
    line = next((line for line in log_text(server).splitlines() if line.startswith(marker)), None)
    if line is None or not line.endswith(" mercs"):
        raise SmokeFailure(f"the server never logged '{marker}'")
    return int(line.rsplit(" ", 2)[-2])


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--server-executable", type=Path, default=ROOT / "build/JA2_ENGLISH.app/Contents/MacOS/JA2_ENGLISH")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def seed_victory(server_root, states, sequence, outcome="starter-victory"):
    """Publish one exact starter-victory (or starter-defeat) trigger for the current battle world."""
    if len(states) != 2 or states[0]["world"] != states[1]["world"] or not states[0]["ready"]:
        raise SmokeFailure("seeded victory requires two ready clients on the same world")
    text = f"JA2_COOP_CONTROLLED_BATTLE_V1 {outcome} {states[0]['world']} {states[0]['turn_serial']}\n"
    temporary = server_root / f"controlled-battle-trigger.request.{sequence}"
    with temporary.open("x", encoding="ascii") as output:
        output.write(text)
        output.flush()
        os.fsync(output.fileno())
    os.link(temporary, server_root / "controlled-battle-trigger.txt")
    return {"world": states[0]["world"], "turn_serial": states[0]["turn_serial"], "sequence": sequence}


def players_may_act(states):
    """Both clients show the same battle world with the players to move: not a fight on the enemy's turn,
    as after an ambush, nor an interrupt."""
    return (len(states) == 2 and all(state.get("ready") and not state["commands_blocked"] and not state["interrupt_phase"] and
                                     not (state["turn_based"] and state["in_combat"] and state["team"] != 0) for state in states) and
            (states[0]["world"], states[0]["turn_serial"]) == (states[1]["world"], states[1]["turn_serial"]))


def second_wave(states, won_turn):
    """Both clients are in combat again in a later turn than the seeded win's: stock's second wave."""
    return len(states) == 2 and all(state.get("ready") and state["in_combat"] and state["turn_serial"] > won_turn
                                    for state in states)


def fight_goes_on(states):
    """Both clients are in combat and see a living enemy: after a seeded win, reinforcements in the same turn."""
    return len(states) == 2 and all(state.get("ready") and state["in_combat"] and
                                    any(actor["hostile"] and actor["in_sector"] and actor["life"] > 0 for actor in state["actors"])
                                    for state in states)


def interrupt_to_pass(states, passed):
    """The client and merc whose vote a granted player interrupt still waits for, or None. `passed` holds
    the (grant, merc) votes already given: the server holds the enemy's turn until every such merc passed."""
    if len(states) != 2 or any(not state.get("ready") or state["interrupt_phase"] != 2 for state in states):
        return None
    serial = states[0]["interrupt_serial"]
    if states[1]["interrupt_serial"] != serial:
        return None
    return turn_candidate(states, 0, interrupt=True, completed={merc for grant, merc in passed if grant == serial})


def wait_players_turn(probes, guard, timeout, evidence=None):
    """The states of both clients once the players may act: the seeded victory needs an idle battle. A fight
    that opens on the enemy's turn can hold for the players: they pass each interrupt they are granted
    (evidence "passes") and fight on when the army offers surrender (evidence "surrender_answers")."""
    from full_engine_coop_installed_surrender import answer_if_offered
    evidence = {} if evidence is None else evidence
    deadline = time.monotonic() + timeout
    states, passed = None, set()
    while time.monotonic() < deadline:
        states = _states(probes, deadline, guard)
        if players_may_act(states):
            return states
        waiting = interrupt_to_pass(states, passed)
        if waiting:
            sender, merc = waiting
            serial = states[0]["interrupt_serial"]
            reply = probes[sender].receive(probes[sender].send("PASS_INTERRUPT", *merc, serial),
                                           ("pass_interrupt", "error"), deadline, guard)
            if reply.get("kind") == "pass_interrupt" and reply.get("submitted"):
                passed.add((serial, merc))
            evidence.setdefault("passes", []).append({"serial": serial, "client": sender, "merc": list(merc), "reply": reply})
        elif all(state.get("ready") and state["in_combat"] and state["team"] != 0 for state in states):
            answer_if_offered(probes, guard, deadline, "continue-fighting", evidence)
        time.sleep(0.3)
    turn = [{key: state.get(key) for key in ("world", "turn_serial", "team", "in_combat", "commands_blocked", "interrupt_phase")}
            for state in states or []]
    raise SmokeFailure(f"the players never got to act in the battle: {turn}")


def battle_view(state):
    """What a client shows of the fight: whose turn, the interrupt, and every merc's and visible enemy's life."""
    view = {key: state.get(key) for key in ("ready", "world", "turn_serial", "team", "turn_based", "in_combat",
                                            "commands_blocked", "interrupt_phase", "interrupt_serial")}
    view["life"] = {f"{actor['slot']}{'!' if actor['hostile'] else ''}": actor["life"] for actor in state.get("actors", [])}
    return view


def exit_grids(server, destination):
    found = []
    for line in log_text(server).splitlines():
        if not line.startswith(EXIT_MARKER):
            continue
        fields = dict(part.split("=", 1) for part in line[len("[co-op entry test] "):].split()[1:])
        source = int(line[len(EXIT_MARKER):].split()[0])
        target = tuple(int(value) for value in fields["destination"].split(","))
        if target == destination:
            found.append((source, int(fields["grid"])))
    return found


WORLD_MARKER = "[co-op entry test] world="


def world_exit_blocks(server, sector):
    """Each reported world of a sector, in order: its exits as (source, destination, grid)."""
    blocks, current = [], None
    for line in log_text(server).splitlines():
        if line.startswith(WORLD_MARKER):
            fields = dict(part.split("=", 1) for part in line[len("[co-op entry test] "):].split())
            current = None
            if tuple(int(value) for value in fields["sector"].split(",")) == tuple(sector):
                current = []
                blocks.append(current)
        elif line.startswith(EXIT_MARKER) and current is not None:
            fields = dict(part.split("=", 1) for part in line[len("[co-op entry test] "):].split()[1:])
            current.append((int(fields["source"]), tuple(int(value) for value in fields["destination"].split(",")),
                            int(fields["grid"])))
    return blocks


def may_hide(tile, target, columns):
    """True when a merc standing on `tile` may hide `target` in stock's
    isometric view: a body is drawn up to about 50 px above its feet, over
    the tiles behind it (screen x = (column - row) * 20, y = (column + row) *
    10). Generous, so a tile it clears truly shows."""
    columns_ahead = tile % columns - target % columns
    rows_ahead = tile // columns - target // columns
    return abs(columns_ahead - rows_ahead) <= 2 and -2 <= columns_ahead + rows_ahead <= 6


def clear_view_of(probes, guard, timeout, target):
    """As a player does before clicking a tile the squad stands in front of:
    every merc that may hide `target` walks (its owner's MOVE) to the nearest
    free tile that does not. Returns the moves as [slot, from, to]."""
    from full_engine_coop_installed_npc_dialogue import walk_onto
    moves = []
    for _ in range(8):
        states = _states(probes, time.monotonic() + timeout, guard)
        columns, rows = states[0]["columns"], states[0]["rows"]
        hiding = [actor for actor in states[0]["actors"]
                  if actor["team"] == 0 and may_hide(actor["grid"], target, columns)]
        if not hiding:
            return moves
        merc = hiding[0]
        identity = [merc["slot"], merc["inc"]]
        sender = next((index for index, state in enumerate(states)
                       if identity in [list(actor) for actor in state["assigned"]]), None)
        if sender is None:
            raise SmokeFailure(f"no client owns the merc {identity} that hides the tile {target}")
        taken = {actor["grid"] for actor in states[0]["actors"]}
        here = (merc["grid"] % columns, merc["grid"] // columns)
        tiles = []
        for row in range(target // columns - 6, target // columns + 7):
            for column in range(target % columns - 6, target % columns + 7):
                tile = row * columns + column
                if (0 <= row < rows and 0 <= column < columns and tile != target and tile not in taken and
                        not may_hide(tile, target, columns)):
                    tiles.append(tile)
        tiles.sort(key=lambda tile: ((tile % columns - here[0]) ** 2 + (tile // columns - here[1]) ** 2, tile))
        landed = walk_onto(probes, guard, sender, merc, tiles, timeout,
                           f"no tile near the merc {identity} cleared the view of {target}")
        moves.append([merc["slot"], merc["grid"], landed])
    raise SmokeFailure(f"the squad still hides the tile {target} after {moves}")


def take_trapdoor(probes, guard, server, clients, trapdoor, squad, timeout, evidence):
    """The trapdoor at `trapdoor`, seen by the clients: both clients' views of
    the server's live exit-grid table list it down to (10,1,1). The squad
    steps aside from in front of it (clear_view_of), a click opens stock's
    exit menu and its OK walks the selected merc onto it and takes the squad
    of `squad` mercs down to the basement, entered and secured for peaceful
    play. Returns the merc's walk."""
    from full_engine_coop_installed_npc_dialogue import LEAVE_ACCEPTED, conversations
    deadline = time.monotonic() + timeout
    while True:
        views = paired_query(probes, "EXIT_GRIDS", "exit_grids", deadline, guard)
        if all(view["bound"] and [trapdoor, 10, 1, 1] in [[exit[0], *exit[2:]] for exit in view["exits"]]
               for view in views):
            break
        if time.monotonic() >= deadline:
            raise SmokeFailure(f"the clients' exit grids do not show the trapdoor at {trapdoor}: {views}")
        time.sleep(0.1)
    evidence["client_exit_grids"] = [{key: view[key] for key in ("revision", "world", "sector", "exits")}
                                     for view in views]
    # Mercs may stand in front of the trapdoor on the screen (after the
    # climb up the stairs land on the next tile); as a player would, they
    # step aside first, or a click selects a merc instead.
    evidence["trapdoor_cleared"] = clear_view_of(probes, guard, timeout, trapdoor)
    record = conversations(probes[:1], guard, time.monotonic() + timeout)[0]
    selected = record["selected"]
    state = _states(probes[:1], time.monotonic() + timeout, guard)[0]
    walker = actor_of(state, selected)
    if walker is None or walker["grid"] == trapdoor:
        raise SmokeFailure("the selected merc already stood on the trapdoor; the menu's walk is not exercised")
    counts = tactical_counts(server, clients)
    checkpoints = log_text(server).count(CHECKPOINT_MARKER)
    a10_secured = max(_secured_marker_sectors(server), default=0)
    down = "[dedicated] exit-grid traversal accepted to (10,1,1)"
    relocated = "[dedicated] exit-grid group relocated to (10,1,1)"
    entered = "[dedicated] peaceful sector entered (10,1,1)"
    if down in log_text(server):
        raise SmokeFailure("an exit down to (10,1,1) was taken before the trapdoor click")
    before = {marker: log_text(server).count(marker) for marker in (relocated, entered)}
    deadline = time.monotonic() + timeout
    evidence["trapdoor_point"] = list(click_exit(
        probes[0], guard, deadline, trapdoor,
        lambda: down in log_text(server) or LEAVE_ACCEPTED in log_text(server), walk=True))
    trace = trace_walk(probes[0], guard, server, selected, walker["grid"], down, LEAVE_ACCEPTED, timeout)
    evidence["trapdoor_walk"] = trace
    failure = check_walk(trace, trapdoor)
    if failure:
        raise SmokeFailure(failure)
    if mercs_in(server, down) != squad:
        raise SmokeFailure(f"the trapdoor took {mercs_in(server, down)} mercs down, not the squad's {squad}")
    evidence["trapdoor_accepted"] = next(line for line in log_text(server).splitlines() if line.startswith(down))
    wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
    wait_count(server, relocated, before[relocated] + 1, timeout)
    wait_count(server, entered, before[entered] + 1, timeout)
    wait_tactical(server, clients, counts, timeout)
    deadline = time.monotonic() + timeout
    while max(_secured_marker_sectors(server), default=0) <= a10_secured:
        if time.monotonic() >= deadline:
            raise SmokeFailure("the basement was not secured for peaceful play after the trapdoor")
        time.sleep(0.1)
    evidence["trapdoor_traversal_verified"] = True
    return trace


def wait_count(managed, marker, count, timeout):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if log_text(managed).count(marker) >= count:
            return
        time.sleep(0.1)
    raise SmokeFailure(f"{managed.name} did not reach '{marker}' #{count}")


def wait_tactical(server, clients, counts, timeout):
    """Wait for the next playable world on the server and both renderers."""
    wait_count(server, TACTICAL_SERVER_MARKER, counts[0] + 1, timeout)
    for client, count in zip(clients, counts[1:]):
        wait_count(client, TACTICAL_PRESENTATION_READY_MARKER, count + 1, timeout)


def tactical_counts(server, clients):
    return [log_text(server).count(TACTICAL_SERVER_MARKER)] + [
        log_text(client).count(TACTICAL_PRESENTATION_READY_MARKER) for client in clients]


def actor_of(state, identity):
    matches = [actor for actor in state["actors"] if [actor["slot"], actor["inc"]] == list(identity)]
    return matches[0] if len(matches) == 1 else None


def travel_and_enter_a10(probes, guard, server, clients, run, timeout, evidence):
    """After a shared return from A9: travel the squad to A10 through Screen
    input (non-leader orders, leader runs time) and enter it, peacefully or by
    winning its native battle (seeded). Returns fresh probes once A10 is
    secured for peaceful play."""
    # 2. Travel A9 -> A10 (any player), the time leader advances time.
    initial = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2)
    leader = next(index for index, value in enumerate(initial["campaign"]) if value["local_leader"])
    follower = 1 - leader
    deadline = time.monotonic() + timeout
    selected = wait_ui(probes[follower], deadline, guard,
                       lambda value: value["ready"] and value["enabled"] and value["selected"] != [0, 0])
    identity = selected["selected"]
    # Stock's map order with the mouse (S5b); the client keeps its last
    # receipt (the earlier return) across re-admission, so the helper waits
    # for a newer one.
    order_travel(probes[follower], selected, [9, 1], [10, 1], deadline, guard)
    return enter_a10_after_travel(probes, guard, server, clients, run, timeout, evidence, leader, follower, identity)


def enter_a10_after_travel(probes, guard, server, clients, run, timeout, evidence, leader, follower, identity):
    """The squad `identity` travels to A10: the time leader runs the time and
    any player enters A10, peacefully or by winning its native battle (seeded).
    Returns fresh probes once A10 is secured for peaceful play."""
    _, running = apply_time(probes[leader], 4, time.monotonic() + timeout, guard)

    def at_a10(snapshot):
        group = group_with_id(snapshot, identity)
        return group["x"] == 10 and group["y"] == 1 and not group["between"]
    reached = wait_shared(probes, guard, timeout,
                          lambda snapshot: snapshot["campaign"][0]["arrival"]["stage"] == 2 or
                          (at_a10(snapshot) and not snapshot["campaign"][0]["arrival"]["decision"]))
    arrival = reached["campaign"][0]["arrival"]
    previous = max(_secured_marker_sectors(server))
    counts = tactical_counts(server, clients)
    if arrival["decision"]:
        # 3a. A hostile A10: enter its native battle and win it (seeded).
        if (arrival["x"], arrival["y"], arrival["z"]) != (10, 1, 0) or arrival["kind"] != 3:
            raise SmokeFailure("travel reached an unexpected native arrival decision")
        print("Squad travelled A9 -> A10; the native battle decision is prepared on both clients.", flush=True)
        deadline = time.monotonic() + timeout
        entry = wait_ui(probes[follower], deadline, guard,
                        lambda value: value["ready"] and value["enabled"] and value["decision"] == arrival["decision"])
        press_battle(probes[follower], entry, "go_to_sector", deadline, guard)
        if arrival["native_placement"]:
            evidence["a10_placement"] = place_squads(probes, guard, timeout)
        wait_tactical(server, clients, counts, timeout)
        evidence["a10_battle_entered"] = True
        probes = [_Probe(client) for client in clients]
        evidence["a10_trigger"] = seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 2)
    else:
        # 3b. A peaceful A10: the leader pauses, then any player enters it with
        # stock's Tactical button under the map (S3e).
        print("Squad travelled A9 -> A10 and arrived peacefully; entering the sector from the map.", flush=True)
        apply_time(probes[leader], 1, time.monotonic() + timeout, guard, running["time_result"]["request_id"])
        deadline = time.monotonic() + timeout
        wait_ui(probes[follower], deadline, guard,
                lambda value: value["ready"] and value["enabled"] and value["decision"] == 0 and
                value["selected"] == identity and not value["action_pending"])
        from full_engine_coop_installed_map_time import press_exit
        evidence["a10_tactical_button"] = press_exit(probes[follower], guard, deadline, "tactical")["tactical_rect"]
        wait_for_marker(server, "[dedicated] peaceful sector entered (10,1,0)", timeout)
        wait_tactical(server, clients, counts, timeout)
        evidence["a10_entered_peacefully"] = True
        probes = [_Probe(client) for client in clients]
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline and not [v for v in _secured_marker_sectors(server) if v > previous]:
        guard()
        time.sleep(0.1)
    if not [v for v in _secured_marker_sectors(server) if v > previous]:
        raise SmokeFailure("A10 was not secured for peaceful play")
    return probes


def main(argv=None):
    args = parse_arguments(argv)
    fixture, shipping, client_exe = (path.resolve(strict=True) for path in
                                      (args.fixture_executable, args.server_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry" or shipping.name != "JA2_ENGLISH":
        raise SmokeFailure("exit-grid probe requires the test-only host and a separate shipping Resume host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-exit-grid-"))
    print(f"Installed exit-grid logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b", "server-resume"):
        make_run_root(run / name, ja2_ini, configuration, roots)
    for name in ("server-state", "client-a-state", "client-b-state"):
        make_private_directory(run / name)
    evidence = {"qualification_scope": "seeded_native_victory_hideout_exit_grid_menu", "seeded_native_fixture": True,
                "exit_grid_available": False, "a10_entered_peacefully": False,
                "physical_input_verified": False, "paint_verified": False, "unseeded_combat_verified": False,
                "a10_battle_entered": False, "exit_grid_traversal_verified": False, "basement_entered": False,
                "miguel_observed": False, "shipping_cold_resume_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients)
        probes = [_Probe(client) for client in clients]

        # 1. Starter battle in A9: seeded victory; the sector stays loaded.
        evidence["starter_trigger"] = seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
        deadline = time.monotonic() + timeout
        while not _secured_marker_sectors(server):
            if time.monotonic() > deadline:
                raise SmokeFailure("the seeded A9 victory never secured the sector")
            time.sleep(0.2)

        # 2. Stock's way down into Miguel's basement (A10 has no surface exit
        # grid): Enrico's letter to Fatima, who leads the squad across A9 and
        # A10 to her hideout. These are the NPC dialogue probe's steps; imported
        # here, because that module imports this one.
        from full_engine_coop_installed_npc_dialogue import (
            FATIMA, LEAVE_ACCEPTED, basement_exit_menu, conversations, follow_into_a10, follow_npc_once,
            follow_to_hideout, give_letter, letter_holder, miguel_reads_letter, settle_basement, talk_to_npc,
        )
        states = _states(probes, time.monotonic() + timeout, guard)
        if letter_holder(states[1]) and not letter_holder(states[0]):
            probes.reverse()
            evidence["acting_client"] = "client-b"
        else:
            evidence["acting_client"] = "client-a"
        talk_to_npc(probes, guard, server, FATIMA, timeout, evidence, from_afar=True)
        give_letter(probes, guard, timeout, evidence)
        follow_npc_once(probes, guard, server, FATIMA, timeout, evidence)
        clients = [probe.managed for probe in probes]
        probes, guard = follow_into_a10(probes, guard, server, clients, run / "server", timeout, evidence)
        probes, guard = follow_to_hideout(probes, guard, server, clients, timeout, evidence)
        evidence["basement_entered"] = True
        miguel_reads_letter(probes, guard, server, timeout, evidence)
        evidence["miguel_observed"] = True
        settle_basement(probes, guard, timeout, evidence)

        # 3. The basement's exit up to A10 with stock's exit menu, before anyone
        # is recruited: Cancel first closes the menu with nothing sent and the
        # merc unmoved; then the click on the exit tile, from where the merc
        # stands, and the menu's OK walks the merc onto the tile and takes the
        # exit for the squad on arrival (11.26).
        basement_exit_menu(probes, guard, server, timeout, evidence)
        exits = exit_grids(server, (10, 1, 0))
        evidence["exit_grid_available"] = bool(exits)
        if not exits:
            raise SmokeFailure("the basement lists no exit grid up to A10")
        source, landing = exits[-1]
        evidence["exit_grid"] = {"source": source, "destination_grid": landing, "destination": [10, 1, 0]}
        if "has been recruited" in log_text(server):
            raise SmokeFailure("someone was recruited in the basement; Ira's record would send the squad up")
        record = conversations(probes[:1], guard, time.monotonic() + timeout)[0]
        if record["conversation"]:
            raise SmokeFailure("a conversation stood open in the basement before the exit")
        selected = record["selected"]
        state = _states(probes[:1], time.monotonic() + timeout, guard)[0]
        walker = actor_of(state, selected)
        if walker is None or walker["grid"] == source:
            raise SmokeFailure("the selected merc already stood on the exit tile; the menu's walk is not exercised")
        if any(actor["grid"] == source for actor in state["actors"]):
            raise SmokeFailure(f"someone stood on the exit tile {source}")
        counts = tactical_counts(server, clients)
        checkpoints = log_text(server).count(CHECKPOINT_MARKER)
        basement_secured = max(_secured_marker_sectors(server))
        a10_worlds = len(world_exit_blocks(server, (10, 1, 0)))
        accepted = "[dedicated] exit-grid traversal accepted to (10,1,0)"
        deadline = time.monotonic() + timeout
        evidence["exit_point"] = list(click_exit(
            probes[0], guard, deadline, source,
            lambda: accepted in log_text(server) or LEAVE_ACCEPTED in log_text(server), walk=True))
        trace = trace_walk(probes[0], guard, server, selected, walker["grid"], accepted, LEAVE_ACCEPTED, timeout)
        evidence["walk"] = trace
        failure = check_walk(trace, source)
        if failure:
            raise SmokeFailure(failure)
        evidence["exit_accepted"] = next(line for line in log_text(server).splitlines() if line.startswith(accepted))
        squad = mercs_in(server, "[dedicated] hideout traversal accepted to (10,1,1)")
        if mercs_in(server, accepted) != squad:
            raise SmokeFailure(f"the exit took {mercs_in(server, accepted)} mercs up, not the squad's {squad}")
        wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
        wait_for_marker(server, "[dedicated] exit-grid group relocated to (10,1,0)", timeout)
        wait_for_marker(server, "[dedicated] peaceful sector entered (10,1,0)", timeout)
        wait_tactical(server, clients, counts, timeout)
        deadline = time.monotonic() + timeout
        while max(_secured_marker_sectors(server)) <= basement_secured:
            if time.monotonic() >= deadline:
                raise SmokeFailure("A10 was not secured for peaceful play after the exit up")
            time.sleep(0.1)
        evidence["exit_grid_traversal_verified"] = True
        # The hideout trapdoor (GOTO_HIDEOUT's exit grid, kept in A10's map
        # temp file) survives the round trip: the sector saves on the way down
        # and up append to that file, they must not empty it.
        deadline = time.monotonic() + timeout
        trapdoor = []
        while not trapdoor:
            blocks = world_exit_blocks(server, (10, 1, 0))
            if len(blocks) > a10_worlds:
                trapdoor = [exit for exit in blocks[-1] if exit[1] == (10, 1, 1)]
            if not trapdoor and time.monotonic() >= deadline:
                raise SmokeFailure("A10, loaded again after the basement, lost the hideout trapdoor down to (10,1,1)"
                                   f" (its exits: {blocks[-1] if len(blocks) > a10_worlds else 'not reported'})")
            if not trapdoor:
                time.sleep(0.1)
        evidence["trapdoor_after_round_trip"] = {"source": trapdoor[-1][0], "destination": [10, 1, 1],
                                                 "destination_grid": trapdoor[-1][2]}
        guard = qualification_guard(server, clients, planned_reconnects=3)
        probes = [_Probe(client) for client in clients]
        groups = paired_query(probes, "GROUPS", "groups", time.monotonic() + timeout, guard)
        if not [group for group in groups[0]["groups"] if (group["x"], group["y"], group["z"]) == (10, 1, 0)]:
            raise SmokeFailure("no player group stands in A10 after the exit up")
        evidence["surface_groups"] = groups
        checkpoints = log_text(server).count(CHECKPOINT_MARKER)
        print(f"Exit grid taken: the merc walked {trace} onto {source} and the squad of {squad} climbed up to A10.",
              flush=True)

        # 3b. The trapdoor, seen by the clients: the server replicates its live
        # exit-grid table, so the clients' exit lookup finds the trapdoor their
        # map file lacks. Its click opens stock's exit menu, whose OK walks the
        # merc onto it and takes the squad down again.
        trapdoor = evidence["trapdoor_after_round_trip"]["source"]
        trace = take_trapdoor(probes, guard, server, clients, trapdoor, squad, timeout, evidence)
        guard = qualification_guard(server, clients, planned_reconnects=4)
        probes = [_Probe(client) for client in clients]
        checkpoints = log_text(server).count(CHECKPOINT_MARKER)
        print(f"Trapdoor taken: both clients saw it at {trapdoor}; the merc walked {trace} onto it and the squad of "
              f"{squad} went down to the basement again.", flush=True)

        # 4. Return to the map and resume cold on the shipping host.
        latest = max(_secured_marker_sectors(server))
        returns = log_text(server).count(RETURNING_MARKER)
        evidence["final_return"] = return_from_secured_sector(probes, guard, server, timeout, previous=latest - 1)
        if log_text(server).count(RETURNING_MARKER) <= returns:
            raise SmokeFailure("the final return did not reach the server")
        wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        resume_port = free_loopback_port()
        resumed = supervisor.start("server-resume", server_command(shipping, run / "server-state", resume_port, "resume"),
                                   run / "server-resume", environment)
        wait_for_marker(resumed, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{resume_port}", timeout)
        evidence["shipping_cold_resume_verified"] = True
        supervisor.stop(resumed, expected_exit=0, timeout_seconds=120)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print("PASS: seeded A9 victory; Fatima led the squad through A10 into Miguel's basement; a click on the "
              "basement's exit tile opened stock's exit menu, whose OK walked the merc onto the tile and took the exit "
              "up to A10 for the squad on arrival; A10 kept the hideout trapdoor, both clients saw it through the "
              "server's live exit-grid table and its click took the squad down again; final return, checkpoint and "
              "shipping cold resume.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed exit-grid traversal failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "exit-grid-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
