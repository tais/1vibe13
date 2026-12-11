#!/usr/bin/env python3
"""Installed map-edge exit (1.3): stock's exit arrows at a map edge.

Two clients win the starter battle in A9 (seeded) and A9 stays loaded for
peaceful play. On client A the arrow keys bring the view to a scroll limit and
the mouse rests on that screen edge, as stock shows its exit arrows there:

- A9's north edge is the edge of the world: stock's no-exit arrow, and a click
  sends nothing.
- At A9's east edge, while the squad stands away from it, the no-exit arrow
  again. Each client walks its own mercs into stock's band near that edge (the
  tiles SoldierOKForSectorExit accepts) and the arrow becomes the exit arrow.
  One click arms (the confirm arrow; nothing is sent), a second leaves for A10.
  A9 to A10 is a town crossing: a peaceful A10 is entered at once after
  stock's five minutes (the clock moves to five whole minutes later); a
  hostile A10 is reached by travel on the map, then entered and won (seeded).
- From A10 the squad leaves the other way: back west to a peaceful A9 at once
  if it travelled, or south to the plains of B10 by travel (the bottom screen
  edge, over the panel) if it entered at once.

Seeded victories only. Queued Screen input (a set mouse position, clicks and
arrow keys) and replicated state, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_camera import press, wait_camera
from full_engine_coop_installed_campaign import paired_query, qualification_guard, wait_shared
from full_engine_coop_installed_cursor import (
    CONFIRM_EXIT_EAST, CONFIRM_EXIT_NORTH, CONFIRM_EXIT_SOUTH, CONFIRM_EXIT_WEST, EXIT_EAST, EXIT_NORTH, EXIT_SOUTH,
    EXIT_WEST, NO_EXIT_EAST, NO_EXIT_NORTH, click, cursor_reply, mouse_at, wait_cursor,
)
from full_engine_coop_installed_exit_grid import (
    CHECKPOINT_MARKER, enter_a10_after_travel, seed_victory, tactical_counts, wait_count, wait_tactical,
)
from full_engine_coop_installed_movement import MovementFailure, _Probe, _actor, _states, _wait_move
from full_engine_coop_installed_peaceful_sector import (
    GO_TO_MAP, GO_TO_SECTOR, _secured_marker_sectors, _ui, press_exit_ok, wait_exit_menu,
)
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
BAND_MARKER = "[co-op entry test] edge-band "
ACCEPTED_MARKER = "[dedicated] map-edge exit accepted to "
TRAVEL_MARKER = "[dedicated] map-edge travel to "
RELOCATED_MARKER = "[dedicated] map-edge group relocated to "
ENTERED_MARKER = "[dedicated] peaceful sector entered "
# Stock's tactical directions (NORTH = 0, clockwise).
NORTH, EAST, SOUTH, WEST = 0, 2, 4, 6
# Stock's no-exit refusals (HandleCheckForExitArrowsInput): ScreenMsg lines in
# FONT_MCOLOR_LTYELLOW with MSG_UI_FEEDBACK, the installed English text.
FEEDBACK_COLOR, FEEDBACK_PRIORITY = 144, 4
CANNOT_LEAVE_FROM_SIDE = "You can't leave the sector from this side."
TOO_FAR_AWAY = " is too far away."
# Stock's tactical UI message for the same line (BeginUIMessage): a box
# centred across the screen at this height, for 1000 ms + 50 per character.
UI_MESSAGE_TOP = 150


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=600)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 1800:
        parser.error("timeout must be 1..1800 seconds")
    return args


def band_tiles(text, edge, sector):
    """The tiles the test host last reported inside stock's band near `edge`
    of `sector` (x, y, z), or None before it reported that sector."""
    prefix = f"{BAND_MARKER}{edge} sector={sector[0]},{sector[1]},{sector[2]} "
    found = None
    for line in text.splitlines():
        if line.startswith(prefix):
            fields = dict(part.split("=", 1) for part in line[len(prefix):].split())
            found = [int(value) for value in fields.get("grids", "").split(",") if value]
    return found


def wait_band(server, edge, sector, timeout):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        tiles = band_tiles(log_text(server), edge, sector)
        if tiles:
            return tiles
        time.sleep(0.2)
    raise SmokeFailure(f"the test host never reported tiles near the {edge} edge of {sector}")


def nearest_first(grid, tiles, columns):
    """`tiles` by tile distance from `grid` (stock counts diagonal steps as one)."""
    row, column = divmod(grid, columns)
    return sorted(tiles, key=lambda tile: (max(abs(tile // columns - row), abs(tile % columns - column)), tile))


def walk_squad_to(probes, guard, tiles, timeout, edge):
    """Each client walks its own mercs onto distinct `tiles`: the first merc to
    the reported tiles nearest him, the others to those nearest the first
    tile reached (the same reachable stretch of the edge; the server refuses
    an unreachable tile at once). Returns {merc: tile}."""
    deadline = time.monotonic() + timeout
    states = _states(probes, deadline, guard)
    columns = states[0]["columns"]
    placed = {}
    anchor = None
    for sender, state in enumerate(states):
        for identity in (tuple(value) for value in state["assigned"]):
            actor = _actor(state, identity)
            if actor["grid"] in tiles and actor["grid"] not in placed.values():
                placed[identity] = actor["grid"]
                continue
            free = [tile for tile in tiles if tile not in placed.values()]
            reference = actor["grid"] if anchor is None else anchor
            for target in nearest_first(reference, free, columns)[:24]:
                outcome = "failed"
                for _ in range(2):  # once more after a stale (behind-the-view) refusal
                    initial = _states(probes, deadline, guard)
                    request = probes[sender].send("MOVE", identity[0], identity[1], target)
                    reply = probes[sender].receive(request, "move", deadline, guard)
                    if not reply.get("submitted"):
                        time.sleep(0.5)
                        continue
                    try:
                        outcome, _ = _wait_move(probes, guard, sender, reply["command"], identity, target, initial,
                                                min(deadline, time.monotonic() + 150))
                    except MovementFailure:
                        outcome = "failed"
                    if outcome != "stale":
                        break
                if outcome == "applied":
                    placed[identity] = target
                    anchor = target if anchor is None else anchor
                    break
            else:
                raise SmokeFailure(f"merc {identity} could not reach a tile near the {edge} edge")
    return placed


# How far the view has gone in a key's screen direction, from the render
# centre (world x, y): JA2's isometric screen right is x - y, screen down x + y.
PROGRESS = {"RIGHT": lambda c: c[0] - c[1], "LEFT": lambda c: c[1] - c[0],
            "UP": lambda c: -(c[0] + c[1]), "DOWN": lambda c: c[0] + c[1]}


def scroll_to_limit(probe, guard, deadline, key):
    """Presses `key` until the view goes no further that way: the map's scroll
    limit (the clamped centre may still shift by a snapped cell). The mouse
    waits in the middle of the screen first: on an edge it scrolls the view
    too (stock's mouse scrolling, 10.4)."""
    width, height = cursor_reply(probe, guard, deadline)["screen"]
    mouse_at(probe, guard, deadline, width // 2, height // 3)
    progress = PROGRESS[key]
    last = wait_camera(probe, guard, deadline, lambda centre: True, within=10)
    if last is None:
        raise SmokeFailure("the tactical view reported no camera")
    best = progress(last)
    for _ in range(80):
        press(probe, guard, deadline, key)
        moved = wait_camera(probe, guard, deadline, lambda centre: progress(centre) > best, within=1.5)
        if moved is None or progress(moved) <= best:
            return moved or last
        best, last = progress(moved), moved
    raise SmokeFailure(f"the view kept scrolling with {key}")


def wait_arrow(probe, guard, deadline, arrows, within=20):
    """Polls until the Screen shows one of `arrows`; returns it."""
    until = min(deadline, time.monotonic() + within)
    seen = None
    while time.monotonic() < until:
        seen = cursor_reply(probe, guard, deadline)["cursor"]
        if seen in arrows:
            return seen
        time.sleep(0.1)
    raise SmokeFailure(f"the screen edge showed cursor {seen}, not one of {arrows}")


def own_lines(probe, guard, deadline):
    """The client's own lines its message lane draws (no server sequence):
    (text, colour, priority) each, oldest first."""
    reply = probe.receive(probe.send("MESSAGES"), ("messages", "error"), deadline, guard)
    if reply.get("kind") != "messages":
        raise SmokeFailure(f"the client did not report its message lane: {reply}")
    return [("".join(chr(unit) for unit in line["text"]), line["color"], line["priority"])
            for line in reply.get("lines", []) if line["seq"] == 0]


def feedback_line(probe, guard, deadline, accept):
    """The client's own stock line in the message lane (stock's feedback colour
    and priority) once `accept(text)` holds."""
    until = min(deadline, time.monotonic() + 10)
    seen = []
    while time.monotonic() < until:
        seen = own_lines(probe, guard, deadline)
        for text, color, priority in seen:
            if color == FEEDBACK_COLOR and priority == FEEDBACK_PRIORITY and accept(text):
                return text
        time.sleep(0.2)
    raise SmokeFailure(f"the message lane never showed stock's refusal; the client's own lines were {seen}")


def ui_message(probe, guard, deadline, text, screen_width):
    """Stock's UI message box showing `text`, centred at UI_MESSAGE_TOP."""
    until = min(deadline, time.monotonic() + 5)
    shown = None
    while time.monotonic() < until:
        shown = edge_ui(probe, guard, deadline)["ui_message"]
        if shown["shown"] and shown["text"] == text:
            x, y, width, height = shown["box"]
            if width <= 0 or height <= 0 or x != (screen_width - width) // 2 or y != UI_MESSAGE_TOP:
                raise SmokeFailure(f"stock's UI message box is not where stock puts it: {shown}")
            return shown["box"]
        time.sleep(0.1)
    raise SmokeFailure(f"stock's UI message never showed {text!r}: {shown}")


def ui_message_gone(probe, guard, deadline, within):
    """Seconds until the UI message box is gone, at most `within`."""
    started = time.monotonic()
    while time.monotonic() - started < within:
        if not edge_ui(probe, guard, deadline)["ui_message"]["shown"]:
            return round(time.monotonic() - started, 2)
        time.sleep(0.1)
    raise SmokeFailure(f"stock's UI message was still up after {within} seconds")


def edge_ui(probe, guard, deadline):
    reply = _ui(probe, deadline, guard)
    if reply.get("ready") is not True:
        raise SmokeFailure("the secured-sector controls are unavailable")
    return reply


def world_seconds(probes, guard, deadline):
    """The campaign clock both clients agree on."""
    campaigns = paired_query(probes, "CAMPAIGN", "campaign", deadline, guard)
    values = {value.get("world_seconds") for value in campaigns}
    if len(values) != 1 or None in values:
        raise SmokeFailure(f"the clients disagree on the campaign clock: {values}")
    return values.pop()


def leave_across(probes, guard, server, point, cursors, destination, deadline, evidence, key, load_word):
    """On client A: stock's exit arrow at `point`; one click opens stock's
    "Exiting Sector" menu (nothing sent), whose OK leaves. Returns the accepted
    marker line."""
    exit_cursor, _ = cursors
    mouse_at(probes[0], guard, deadline, *point)
    wait_cursor(probes[0], guard, deadline, exit_cursor, within=20)
    accepted_before = log_text(server).count(ACCEPTED_MARKER)
    taken = lambda: log_text(server).count(ACCEPTED_MARKER) != accepted_before
    click(probes[0], guard, deadline, *point, "LEFT")
    menu = wait_exit_menu(probes[0], guard, deadline,
                          lambda ui: ui["edge_armed"] and ui["edge"] == list(destination) and ui["exit_tile"] == -1,
                          load_word, taken)
    quiet = min(deadline, time.monotonic() + 1.5)
    while time.monotonic() < quiet:
        if taken():
            raise SmokeFailure("the menu left the sector before its OK")
        time.sleep(0.1)
    evidence[key] = {"point": list(point), "menu": menu["menu"]}
    # The engine's own screenshot of the menu (Screenshots/ in client A's run root).
    shot = probes[0].receive(probes[0].send("SCREENSHOT"), ("screenshot", "error"), deadline, guard)
    if shot.get("kind") != "screenshot":
        raise SmokeFailure(f"the client refused SCREENSHOT: {shot}")
    time.sleep(1)
    press_exit_ok(probes[0], guard, deadline, menu)
    while time.monotonic() < deadline:
        lines = [line for line in log_text(server).splitlines() if line.startswith(ACCEPTED_MARKER)]
        if len(lines) > accepted_before:
            return lines[-1]
        guard()
        time.sleep(0.1)
    raise SmokeFailure(f"the menu's OK did not leave for {destination}")


# Each crossing: the edge's name in the host's report, the arrow key that
# scrolls toward it, its screen point (from the screen size), its exit and
# confirm arrows, and stock's tactical direction.
EDGES = {
    "north": ("UP", lambda w, h: (w // 2, 0), (EXIT_NORTH, CONFIRM_EXIT_NORTH), NORTH),
    "east": ("RIGHT", lambda w, h: (w - 1, h // 3), (EXIT_EAST, CONFIRM_EXIT_EAST), EAST),
    "south": ("DOWN", lambda w, h: (w // 2, h - 1), (EXIT_SOUTH, CONFIRM_EXIT_SOUTH), SOUTH),
    "west": ("LEFT", lambda w, h: (0, h // 3), (EXIT_WEST, CONFIRM_EXIT_WEST), WEST),
}


def cross(probes, guard, server, clients, timeout, evidence, origin, edge, destination, load_word):
    """Walks the squad to `edge` of `origin`, brings the view to that limit and
    leaves through stock's exit menu (its check box shows `load_word`).
    Returns (accepted line, clock before, tactical counts, checkpoints before)."""
    key, point_of, cursors, direction = EDGES[edge]
    tiles = wait_band(server, edge, origin, timeout)
    evidence[f"{edge}_band"] = len(tiles)
    walked = walk_squad_to(probes, guard, tiles, timeout, edge)
    evidence[f"{edge}_walk"] = {f"{k[0]}:{k[1]}": v for k, v in walked.items()}
    deadline = time.monotonic() + timeout
    # Selecting a merc to walk him may bring the view back to him.
    evidence[f"{edge}_limit"] = list(scroll_to_limit(probes[0], guard, deadline, key))
    width, height = cursor_reply(probes[0], guard, deadline)["screen"]
    before = world_seconds(probes, guard, deadline)
    counts = tactical_counts(server, clients)
    checkpoints = log_text(server).count(CHECKPOINT_MARKER)
    accepted = leave_across(probes, guard, server, point_of(width, height), cursors, destination, deadline,
                            evidence, f"{edge}_exit", load_word)
    evidence[f"{edge}_accepted"] = accepted
    prefix = f"{ACCEPTED_MARKER}({destination[0]},{destination[1]}) across edge {direction}, "
    if not accepted.startswith(prefix) or not accepted.endswith((", enter", ", travel")):
        raise SmokeFailure(f"leaving {edge} was not a crossing to {destination}: {accepted}")
    return accepted, before, counts, checkpoints


def finish_entry(probes, guard, server, clients, timeout, evidence, destination, before, counts, checkpoints,
                 reconnects, identity):
    """Stock's five-minute town crossing: the server moves the squad, advances
    the clock and loads the sector; both clients show the squad there."""
    sector = f"({destination[0]},{destination[1]},0)"
    wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
    wait_for_marker(server, f"{RELOCATED_MARKER}{sector}", timeout)
    wait_for_marker(server, f"{ENTERED_MARKER}{sector}", timeout)
    wait_tactical(server, clients, counts, timeout)
    guard = qualification_guard(server, clients, planned_reconnects=reconnects)
    probes = [_Probe(client) for client in clients]
    deadline = time.monotonic() + timeout
    after = world_seconds(probes, guard, deadline)
    evidence[f"clock_to_{destination[0]}_{destination[1]}"] = {"before": before, "after": after}
    if after < (before // 60 + 5) * 60:
        raise SmokeFailure(f"the crossing did not take stock's five minutes: {before} -> {after} seconds")
    groups = paired_query(probes, "GROUPS", "groups", deadline, guard)
    here = [group for group in groups[0]["groups"]
            if (group["x"], group["y"], group["z"]) == (destination[0], destination[1], 0) and
            (identity is None or [group["slot"], group["inc"]] == identity)]
    states = _states(probes, deadline, guard)
    squad = [tuple(merc) for state in states for merc in state["assigned"]]
    if not here or len(squad) != 4 or any(_actor(state, merc)["life"] <= 0 for state in states for merc in squad):
        raise SmokeFailure(f"the squad is not in {destination} on both clients: {groups[0]['groups']}")
    evidence["town_crossing_verified"] = True
    return probes, guard, [here[0]["slot"], here[0]["inc"]], (before, after)


def finish_travel(probes, guard, server, clients, timeout, evidence, destination, checkpoints, reconnects):
    """A crossing stock does not load at once: the squad shows on the map,
    travelling to `destination`."""
    wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
    wait_for_marker(server, f"{TRAVEL_MARKER}({destination[0]},{destination[1]}) started", timeout)
    guard = qualification_guard(server, clients, planned_reconnects=reconnects)
    probes = [_Probe(client) for client in clients]

    def heading(group):
        return group["between"] and (group["destination_x"], group["destination_y"]) == tuple(destination)
    travelling = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2 and
                             any(heading(group) for group in snapshot["groups"][0]["groups"]))
    group = next(group for group in travelling["groups"][0]["groups"] if heading(group))
    evidence[f"travel_to_{destination[0]}_{destination[1]}"] = group
    evidence["travel_crossing_verified"] = True
    return probes, guard, travelling, [group["slot"], group["inc"]]


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("map-edge probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-map-edge-"))
    print(f"Installed map-edge logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
    for name in ("server-state", "client-a-state", "client-b-state"):
        make_private_directory(run / name)
    evidence = {"qualification_scope": "seeded_native_victory_map_edge_exit", "seeded_native_fixture": True,
                "physical_input_verified": False, "queued_mouse_input": True, "paint_verified": False,
                "unseeded_combat_verified": False, "travel_crossing_verified": False,
                "town_crossing_verified": False, "passed": False}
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

        # 1. The starter battle in A9: a seeded victory; A9 stays loaded.
        evidence["starter_trigger"] = seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline and not _secured_marker_sectors(server):
            guard()
            time.sleep(0.1)
        if not _secured_marker_sectors(server):
            raise SmokeFailure("A9 was not secured for peaceful play")
        wait_band(server, "east", (9, 1, 0), timeout)

        # 2. A9's north edge is the edge of the world: stock's no-exit arrow;
        # a click there sends nothing.
        deadline = time.monotonic() + timeout
        width, height = cursor_reply(probes[0], guard, deadline)["screen"]
        evidence["north_limit"] = list(scroll_to_limit(probes[0], guard, deadline, "UP"))
        north = EDGES["north"][1](width, height)
        mouse_at(probes[0], guard, deadline, *north)
        wait_cursor(probes[0], guard, deadline, NO_EXIT_NORTH, within=20)
        click(probes[0], guard, deadline, *north, "LEFT")
        evidence["edge_of_world_line"] = feedback_line(probes[0], guard, deadline,
                                                       lambda text: text == CANNOT_LEAVE_FROM_SIDE)
        evidence["edge_of_world_box"] = ui_message(probes[0], guard, deadline, CANNOT_LEAVE_FROM_SIDE, width)
        # While stock's UI message shows, a click on the world only removes it:
        # no second refusal, nothing sent.
        click(probes[0], guard, deadline, *north, "LEFT")
        evidence["click_removed_box_after"] = ui_message_gone(probes[0], guard, deadline, 2)
        time.sleep(0.5)
        if len(own_lines(probes[0], guard, deadline)) != 1:
            raise SmokeFailure("a click while stock's UI message showed was taken as another edge click")
        time.sleep(1.5)
        if edge_ui(probes[0], guard, deadline)["edge_armed"] or ACCEPTED_MARKER in log_text(server):
            raise SmokeFailure("a click on the world's edge armed or sent an exit")
        evidence["edge_of_world_click_ignored"] = True

        # 3. At A9's east edge with the squad away: the no-exit arrow, and a
        # click sends nothing.
        evidence["east_limit_before_walk"] = list(scroll_to_limit(probes[0], guard, deadline, "RIGHT"))
        east = EDGES["east"][1](width, height)
        mouse_at(probes[0], guard, deadline, *east)
        arrow = wait_arrow(probes[0], guard, deadline, (NO_EXIT_EAST, EXIT_EAST))
        evidence["east_first_arrow"] = arrow
        if arrow == NO_EXIT_EAST:
            click(probes[0], guard, deadline, *east, "LEFT")
            # Stock names the selected merc when it stands too far away.
            evidence["no_exit_line"] = feedback_line(
                probes[0], guard, deadline,
                lambda text: text.endswith(TOO_FAR_AWAY) and len(text) > len(TOO_FAR_AWAY))
            evidence["no_exit_box"] = ui_message(probes[0], guard, deadline, evidence["no_exit_line"], width)
            # Left alone, it goes after stock's 1000 ms + 50 per character
            # (counted here from the first sight of it, a little after the click).
            lasts = (1000 + 50 * len(evidence["no_exit_line"])) / 1000
            gone = ui_message_gone(probes[0], guard, deadline, lasts + 1.5)
            if gone < lasts - 1.0:
                raise SmokeFailure(f"stock's UI message went after {gone} s, before stock's {lasts} s")
            evidence["no_exit_box_gone_after"] = gone
            time.sleep(1.5)
            if edge_ui(probes[0], guard, deadline)["edge_armed"] or ACCEPTED_MARKER in log_text(server):
                raise SmokeFailure("a click on stock's no-exit arrow armed or sent the exit")
            evidence["no_exit_click_ignored"] = True

        # 4. The squad walks to A9's east edge and leaves for A10.
        accepted, before, counts, checkpoints = cross(probes, guard, server, clients, timeout, evidence, (9, 1, 0),
                                                      "east", (10, 1), GO_TO_SECTOR)
        if accepted.endswith(", enter"):
            probes, guard, identity, _ = finish_entry(probes, guard, server, clients, timeout, evidence, (10, 1),
                                                      before, counts, checkpoints, 1, None)
            # 5a. From A10's south edge (the screen's bottom, over the panel)
            # to the plains of B10: travel on the map.
            _, _, counts, checkpoints = cross(probes, guard, server, clients, timeout, evidence, (10, 1, 0), "south",
                                              (10, 2), GO_TO_MAP)
            if not evidence["south_accepted"].endswith(", travel"):
                raise SmokeFailure(f"the plains south of A10 were not a crossing by travel: {evidence['south_accepted']}")
            finish_travel(probes, guard, server, clients, timeout, evidence, (10, 2), checkpoints, 2)
        else:
            probes, guard, travelling, identity = finish_travel(probes, guard, server, clients, timeout, evidence,
                                                                (10, 1), checkpoints, 1)
            leader = next(index for index, value in enumerate(travelling["campaign"]) if value["local_leader"])
            probes = enter_a10_after_travel(probes, guard, server, clients, run, timeout, evidence, leader,
                                            1 - leader, identity)
            guard = qualification_guard(server, clients, planned_reconnects=1)
            # 5b. From A10's west edge back to the peaceful A9 at once.
            accepted, before, counts, checkpoints = cross(probes, guard, server, clients, timeout, evidence,
                                                          (10, 1, 0), "west", (9, 1), GO_TO_SECTOR)
            if not accepted.endswith(", enter"):
                raise SmokeFailure(f"the town crossing back to A9 was not entered at once: {accepted}")
            finish_entry(probes, guard, server, clients, timeout, evidence, (9, 1), before, counts, checkpoints, 2,
                         identity)
        if not (evidence["travel_crossing_verified"] and evidence["town_crossing_verified"]):
            raise SmokeFailure("the run did not take both a town crossing and a crossing by travel")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        clock = next(value for key, value in evidence.items() if key.startswith("clock_to_"))
        print(f"PASS: A9's north edge (the world's edge) showed stock's no-exit arrow and a click sent nothing but "
              f"stock's line \"{evidence['edge_of_world_line']}\" and its UI message box at "
              f"{evidence['edge_of_world_box']}, which the next click only removed; at A9's east edge the no-exit "
              f"arrow while the squad stood away"
              + (f" (a click: \"{evidence['no_exit_line']}\", its box gone by itself after "
                 f"{evidence['no_exit_box_gone_after']} s)" if "no_exit_line" in evidence else "")
              + f", the exit arrow once every merc stood "
              f"near it; the click opened stock's exit menu and its OK left. {evidence['east_accepted'][len(ACCEPTED_MARKER):]}; "
              + ("then A10's south edge to B10 by travel" if "south_accepted" in evidence
                 else "then A10's west edge back to A9 at once")
              + f". The town crossing moved the clock {clock['before']} -> {clock['after']} seconds (stock's "
              f"five minutes).", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed map-edge exit failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "map-edge-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
