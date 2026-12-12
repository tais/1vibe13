#!/usr/bin/env python3
"""Installed move preview: a move's action-point cost before it is made (10.10).

Two clients join the untouched starter battle and wait for the players' turn.
On client A the camera is put on the selected merc and the mouse rests, with
the move cursor up, on a free tile three steps away. In turn-based combat
stock's move cursor shows what that move would cost (PlotPath's points); the
client asks the server for exactly that move and its feedback line shows the
server's price. Moving the mouse to another tile prices that one. A
left-click moves there (stock moves on one click in turn-based combat) and,
for a merc walking with his weapon lowered, both clients show him arrive
having spent exactly the previewed points. (Stock's cursor prices a walk
with the weapon raised as a plain walk; that walk costs more, in stock as
here.)

The walk cursor carries stock's number (slice 8): the server's price, on
stock's point (16,14) of the cursor, in white; on a tile the merc can't
afford it flashes white and near-black as stock's does, and it stays while
the move is armed. A set mouse position, queued mouse input, the drawn
feedback line and what the client reports drawing on its cursor, not
painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import time

from full_engine_coop_installed_battle_resume import prepare_run, start_new_battle, wait_for_player_turn
from full_engine_coop_installed_cursor import (
    RUN, STEPS, WALK, click, cursor_reply, mouse_at, wait_cursor, wait_selected,
)
from full_engine_coop_installed_movement import _actor, _states
from full_engine_coop_installed_process_smoke import ProcessSupervisor, SmokeFailure, process_environment

ROOT = Path(__file__).resolve().parents[1]
APPLIED, TERMINAL_REFUSALS = 3, (2, 4, 5)
# Stock's plain standing animation (AnimationStates): the weapon is lowered.
STANDING = 1
SHOWN = re.compile(r"^Move to grid (\d+) \| AP (-?\d+) of (-?\d+)( \| too few points)?")
# Stock's cursor number (slice 8; DrawMouseText in Interface Cursors.cpp):
# FONT_MCOLOR_WHITE, and FONT_NEARBLACK in the dark half of the flash a cost
# above the merc's points gets (CURSORFLASH 150 ms white, INVALID_AP_HOLD
# 500 ms dark).
WHITE, DARK = 208, 141
FLASH_WHITE_MS, FLASH_CYCLE_MS = 150, 650
# The walk and the run cursor's number sits on stock's point (16,14) of the
# cursor, whose box is 35 x 35 with its hotspot at (17,20) in this install.
MOVE_NUMBER_POINT, MOVE_BOX = [16, 14], [17, 20, 35, 35]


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


def shown_price(text):
    """(grid, cost, available, affordable) from the drawn feedback line, or None."""
    match = SHOWN.match(text or "")
    if not match:
        return None
    return int(match.group(1)), int(match.group(2)), int(match.group(3)), match.group(4) is None


def shown_number(reply):
    """The cursor's number from a CURSOR reply when the client composed it and
    drew it on the cursor, else None."""
    number = ((reply or {}).get("decoration") or {}).get("number") or {}
    return number if number.get("shown") and number.get("drawn") else None


def flash_color(flash_ms):
    """The colour stock's flash gives the number `flash_ms` into its cycle."""
    return WHITE if flash_ms % FLASH_CYCLE_MS < FLASH_WHITE_MS else DARK


def check_move_number(cursor, preview):
    """The walk or run cursor shows the server's price as stock's does: on its
    point, not centred, flagged and coloured for what the merc can pay."""
    number = shown_number(cursor)
    box = (cursor.get("decoration") or {}).get("box")
    if cursor.get("cursor") not in (WALK, RUN) or number is None:
        raise SmokeFailure(f"the move cursor carries no number: {cursor}")
    if number["value"] != preview["ap"] or number["invalid"] != (preview["ap"] > preview["available"]):
        raise SmokeFailure(f"the cursor's number is not the server's price {preview}: {number}")
    if number["point"] != MOVE_NUMBER_POINT or number["centred"] or box != MOVE_BOX:
        raise SmokeFailure(f"the move number is not on stock's point {MOVE_NUMBER_POINT} of the box {MOVE_BOX}: "
                           f"box {box}, number {number}")
    if number["color"] != flash_color(number["flash_ms"]) or (not number["invalid"] and number["color"] != WHITE):
        raise SmokeFailure(f"the cursor's number has colour {number['color']} at {number['flash_ms']} ms: {number}")
    if (cursor.get("decoration") or {}).get("bar", {}).get("shown"):
        raise SmokeFailure(f"the move cursor shows a chance bar: {cursor}")
    return number


def move_preview(probe, guard, deadline):
    reply = probe.receive(probe.send("MOVE_PREVIEW"), ("move_preview", "error"), deadline, guard)
    if reply.get("kind") != "move_preview":
        raise SmokeFailure(f"the client did not report its move preview: {reply}")
    return reply


def wait_priced(probe, guard, deadline, grid, within=20):
    """Polls until the feedback holds the server's price for a move to `grid`,
    the drawn line shows it and the cursor carries it; returns the last move
    reply, with the cursor reply under "cursor"."""
    until = min(deadline, time.monotonic() + within)
    reply, cursor = {}, {}
    while time.monotonic() < until:
        reply = move_preview(probe, guard, deadline)
        shown = shown_price(reply.get("text"))
        if reply.get("moving") and reply["preview"]["grid"] == grid and shown and shown[0] == grid:
            cursor = cursor_reply(probe, guard, deadline)
            number = shown_number(cursor)
            if cursor.get("cursor") in (WALK, RUN) and number and number["value"] == reply["preview"]["ap"]:
                return dict(reply, cursor=cursor)
        time.sleep(0.1)
    raise SmokeFailure(f"the move cursor never showed the server's price for grid {grid}: {reply}, cursor {cursor}")


def affordable_reads(probe, guard, deadline, preview, reads=5):
    """Five reads of the cursor over an affordable tile: the number in white."""
    seen = []
    for _ in range(reads):
        number = check_move_number(cursor_reply(probe, guard, deadline), preview)
        if number["invalid"] or number["color"] != WHITE:
            raise SmokeFailure(f"an affordable move's number is not plain white: {number}")
        seen.append(number["color"])
        time.sleep(0.1)
    return seen


def flash_reads(probe, guard, deadline, preview, seconds=2.0, every=0.04):
    """Reads the cursor over a tile the merc can't afford for `seconds`: every
    read flags the number and colours it for its place in stock's flash, and
    both colours show."""
    until, reads = time.monotonic() + seconds, []
    while time.monotonic() < until:
        number = check_move_number(cursor_reply(probe, guard, deadline), preview)
        if not number["invalid"]:
            raise SmokeFailure(f"an unaffordable move's number is not flagged: {number}")
        reads.append((number["flash_ms"], number["color"]))
        time.sleep(every)
    colours = {colour for _, colour in reads}
    if colours != {WHITE, DARK}:
        raise SmokeFailure(f"the unaffordable number never flashed both colours: {sorted(colours)} in {reads}")
    return reads


ARMED = " | click again to move"


def wait_armed(probe, guard, deadline, grid, within=20):
    """Stock's turn-based confirm mode (11.20): after the first click the move
    is armed, the drawn line still prices `grid` and tells the next click
    moves, and the cursor keeps its number (slice 8, D1)."""
    until = min(deadline, time.monotonic() + within)
    reply, cursor = {}, {}
    while time.monotonic() < until:
        reply = move_preview(probe, guard, deadline)
        shown = shown_price(reply.get("text"))
        if (reply.get("moving") and reply["preview"].get("armed") and shown and shown[0] == grid and
                ARMED in (reply.get("text") or "")):
            cursor = cursor_reply(probe, guard, deadline)
            number = shown_number(cursor)
            if number and number["value"] == reply["preview"]["ap"]:
                check_move_number(cursor, reply["preview"])
                return dict(reply, cursor=cursor)
        time.sleep(0.1)
    raise SmokeFailure(f"the first click never armed the move to grid {grid}: {reply}, cursor {cursor}")


def select_lowered(probe, probes, guard, deadline, tries=4):
    """Tab (stock's next merc) until the Screen selects one of the player's
    mercs standing with his weapon lowered; returns (merc, actor). Which merc
    a client starts with varies between runs, and stock's cursor prices a
    raised walk as a plain walk, which costs less."""
    seen = []
    for _ in range(tries):
        merc = tuple(cursor_reply(probe, guard, deadline)["selected"])
        actor = _actor(_states(probes, deadline, guard)[0], merc)
        if actor["animation"] == STANDING:
            return merc, actor
        seen.append((list(merc), actor["animation"]))
        reply = probe.receive(probe.send("SELECT_NEXT_INPUT"), ("select_next_input", "error"), deadline, guard)
        if not reply.get("queued"):
            raise SmokeFailure(f"Tab was not queued: {reply}")
        wait_selected(probe, guard, deadline, lambda selected, merc=merc: selected != merc)
    raise SmokeFailure(f"none of the player's mercs stands with his weapon lowered: {seen}")


def candidate_tiles(state, merc, distance=3):
    """Free tiles `distance` steps from the merc in stock's eight directions,
    farthest from the living enemies first (a walk away from them is the least
    likely to be interrupted)."""
    columns, rows = state["columns"], state["rows"]
    row, column = divmod(merc["grid"], columns)
    occupied = {actor["grid"] for actor in state["actors"] if actor["level"] == merc["level"] and actor["life"] > 0}
    enemies = [divmod(actor["grid"], columns) for actor in state["actors"]
               if actor.get("hostile") and actor["life"] > 0]
    tiles = []
    for dx, dy in STEPS.values():
        r, c = row + distance * dy, column + distance * dx
        if 0 <= r < rows and 0 <= c < columns and r * columns + c not in occupied:
            nearest = min((max(abs(r - er), abs(c - ec)) for er, ec in enemies), default=0)
            tiles.append((-nearest, r * columns + c))
    return [grid for _, grid in sorted(tiles)]


def centre_on(probe, guard, deadline, grid):
    reply = probe.receive(probe.send("CENTER", grid), ("center", "error"), deadline, guard)
    if reply.get("kind") != "center" or not reply.get("centred"):
        raise SmokeFailure(f"the camera could not be put on grid {grid}: {reply}")


def unaffordable_move(probe, guard, deadline, state, actor, step_cost, tries=8):
    """A free tile far enough that the server prices the walk above the merc's
    points: (grid, point, reply), or None. The camera is put on each tile
    tried (a player scrolls there)."""
    distance = max(4, actor["ap"] // max(step_cost, 1) + 2)
    tried = []
    for far in (distance, distance + 3, distance + 6):
        for grid in candidate_tiles(state, actor, far)[:3]:
            if len(tried) >= tries:
                return None
            tried.append(grid)
            centre_on(probe, guard, deadline, grid)
            point = screen_point(probe, guard, deadline, grid)
            if point is None:
                continue
            mouse_at(probe, guard, deadline, *point)
            try:
                wait_cursor(probe, guard, deadline, WALK, within=4)
                answered = wait_priced(probe, guard, deadline, grid, within=8)
            except SmokeFailure:
                continue
            if not answered["preview"]["possible"]:
                return grid, point, answered
            break  # affordable: farther out
    return None


def screen_point(probe, guard, deadline, grid, within=5):
    """A point on the map view that resolves to `grid`, or None."""
    until = min(deadline, time.monotonic() + within)
    while time.monotonic() < until:
        reply = probe.receive(probe.send("GRID_POINT", grid), ("grid_point", "error"), deadline, guard)
        if reply.get("found"):
            return tuple(reply["point"])
        time.sleep(0.2)
    return None


def settled_arrival(probes, guard, deadline, merc, grid, before, settle=3.0, within=60):
    """The merc's points once both clients show him on `grid` with the same
    points for `settle` seconds (stock debits a walk tile by tile), or None."""
    until = min(deadline, time.monotonic() + within)
    last, since = None, None
    while time.monotonic() < until:
        seen = {(_actor(state, merc)["grid"], _actor(state, merc)["ap"]) for state in _states(probes, deadline, guard)}
        if len(seen) == 1:
            value = seen.pop()
            if value != last:
                last, since = value, time.monotonic()
            elif value[0] == grid and value[1] < before and time.monotonic() - since >= settle:
                return value[1]
        time.sleep(0.2)
    return None


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("move-preview probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    run = prepare_run(installed, "ja2-coop-move-preview-", ("server", "client-a", "client-b"))
    print(f"Installed move-preview logs: {run}", flush=True)
    evidence = {"qualification_scope": "starter_battle_move_preview", "seeded_native_fixture": False,
                "physical_input_verified": False, "queued_mouse_input": True, "paint_verified": False,
                "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        server, clients, states = start_new_battle(supervisor, fixture, client_exe, run, environment, timeout)
        probes, guard, states = wait_for_player_turn(clients, server, timeout)
        deadline = time.monotonic() + timeout
        owner = probes[0]
        merc, actor = select_lowered(owner, probes, guard, deadline)
        state = _states(probes, deadline, guard)[0]
        evidence["merc"] = {"id": list(merc), "grid": actor["grid"], "ap": actor["ap"],
                            "animation": actor["animation"]}
        reply = owner.receive(owner.send("CENTER", actor["grid"]), ("center", "error"), deadline, guard)
        if reply.get("kind") != "center" or not reply.get("centred"):
            raise SmokeFailure(f"the camera could not be put on the merc: {reply}")
        # Two priced tiles: the first shows the server answers for the tile
        # under the mouse, the second that it follows the mouse.
        priced = []
        for grid in candidate_tiles(state, actor):
            point = screen_point(owner, guard, deadline, grid)
            if point is None:
                continue
            mouse_at(owner, guard, deadline, *point)
            wait_cursor(owner, guard, deadline, WALK)
            try:
                answered = wait_priced(owner, guard, deadline, grid, within=8)
            except SmokeFailure as error:
                evidence.setdefault("unpriced", []).append({"grid": grid, "why": str(error)})
                continue
            priced.append((grid, point, answered))
            if len(priced) == 2:
                break
        evidence["priced"] = [{"grid": grid, "point": list(point), "reply": reply} for grid, point, reply in priced]
        if len(priced) < 2:
            raise SmokeFailure(f"fewer than two free tiles three steps from merc {merc} were priced")
        for _, _, reply in priced:
            check_move_number(reply["cursor"], reply["preview"])
        # A tile the merc can't afford: stock's flash on the number.
        step_cost = min(reply["preview"]["ap"] for _, _, reply in priced) // 3
        far = unaffordable_move(owner, guard, deadline, state, actor, step_cost)
        if far is None:
            raise SmokeFailure(f"no free tile the server prices above merc {merc}'s {actor['ap']} points")
        evidence["unaffordable"] = {"grid": far[0], "point": list(far[1]), "reply": far[2],
                                    "reads": flash_reads(owner, guard, deadline, far[2]["preview"])}
        # Back to the first tile, the walk away from the enemies.
        grid = priced[0][0]
        centre_on(owner, guard, deadline, actor["grid"])
        point = screen_point(owner, guard, deadline, grid)
        if point is None:
            raise SmokeFailure(f"grid {grid} left the map view after the camera came back to merc {merc}")
        mouse_at(owner, guard, deadline, *point)
        answered = wait_priced(owner, guard, deadline, grid)
        evidence["affordable_colours"] = affordable_reads(owner, guard, deadline, answered["preview"])
        preview = answered["preview"]
        shown_grid, cost, available, affordable = shown_price(answered["text"])
        if (shown_grid, cost, available, affordable) != (grid, preview["ap"], preview["available"],
                                                         preview["possible"]):
            raise SmokeFailure(f"the drawn line does not show the server's price: {answered}")
        if tuple(answered["mover"]) != merc or not preview["possible"] or cost <= 0:
            raise SmokeFailure(f"the server did not price an affordable move for merc {merc}: {answered}")
        state = _states(probes, deadline, guard)
        before = _actor(state[0], merc)["ap"]
        if available != before:
            raise SmokeFailure(f"the price counts {available} points, the merc has {before}")
        previous = (state[0].get("receipt") or {}).get("command", 0)
        # Stock's turn-based confirm mode (11.20): the first click only arms;
        # nothing is sent until the second click.
        click(owner, guard, deadline, *point, "LEFT")
        evidence["armed"] = wait_armed(owner, guard, deadline, grid)
        quiet = min(deadline, time.monotonic() + 1.5)
        while time.monotonic() < quiet:
            current = _states(probes, deadline, guard)[0]
            if current["outstanding"] or (current.get("receipt") or {}).get("command", 0) > previous:
                raise SmokeFailure("the first turn-based click sent the move; stock's confirm mode arms first")
            time.sleep(0.1)
        click(owner, guard, deadline, *point, "LEFT")
        receipt = None
        while time.monotonic() < deadline and receipt is None:
            current = _states(probes, deadline, guard)[0].get("receipt") or {}
            if current.get("command", 0) > previous and current.get("status") in (APPLIED, *TERMINAL_REFUSALS):
                receipt = current
            else:
                time.sleep(0.1)
        evidence["receipt"] = receipt
        if not receipt or receipt.get("status") != APPLIED:
            raise SmokeFailure(f"the left-click did not move the merc: {receipt}")
        after = settled_arrival(probes, guard, deadline, merc, grid, before)
        evidence["points"] = {"before": before, "previewed_cost": cost, "after": after}
        if after is None:
            final = [_actor(s, merc) for s in _states(probes, deadline, guard)]
            raise SmokeFailure(f"merc {merc} never settled on grid {grid} on both clients: "
                               f"{[(a['grid'], a['ap']) for a in final]}")
        if after != before - cost:
            raise SmokeFailure(f"the move cost {before - after} points, the preview said {cost}")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        other = priced[1]
        print(f"PASS: client A's move cursor showed the server's price for merc {merc[0]}:{merc[1]} (grid "
              f"{grid}: {cost} AP of {available}; grid {other[0]}: {other[2]['preview']['ap']} AP), in white on "
              f"stock's point {MOVE_NUMBER_POINT} of the cursor, and flashed white and near-black for grid "
              f"{far[0]} ({far[2]['preview']['ap']} AP); the first left-click armed the move (stock's confirm mode, "
              f"nothing sent, the number stayed), the second walked there and both clients show {before} -> "
              f"{after} points.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed move preview failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "move-preview-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
