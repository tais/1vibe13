#!/usr/bin/env python3
"""Installed strategic-map message list probe (S3d): stock's list in the co-op client's map panel.

After the starter victory at A9, with both players readmitted after its checkpoint, the server
prints one long line and twelve short ones through stock's ScreenMsg (a fixture trigger). Both clients list them in stock's message list in the map's
bottom panel: wrapped at the list's width, newest at the bottom, the up arrow working, the down
arrow grayed and the slider at the foot of its bar. One player then works its list the stock ways,
each step checked on the list's top row and on what the panel drew (the arrows' frames, the
slider's place, the rows):
1. a click on the up arrow scrolls a line up, a right click on it a page; the long line shows
   split into rows that join back into the message;
2. the down arrow held scrolls a line at once and again on release;
3. a press at the bar's top jumps to the first row, at its foot to the last, and in its middle to
   the row stock's formula picks;
4. the wheel over the list scrolls a line each way;
5. Home, Shift+PgDn, End and Shift+PgUp;
6. stock's Up and Down arrows a line each way (S5b: MapScreenMsgScrollUp/Down(1); they ordered
   travel before).
The other player's list stays at its end throughout: the list is each player's own view.
Queued Screen input, not physical OS input or pixels. --miss-arrow is the negative control: the
first click lands just beside the up arrow, on the panel, and the list does not move.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import wait_shared
from full_engine_coop_installed_cursor import click, wheel
from full_engine_coop_installed_drassen_leg import A9, STRATEGIC, Leg
from full_engine_coop_installed_map_time import map_key, middle
from full_engine_coop_installed_map_travel import screenshot, set_resolution, wait_map
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
# Stock's message-arrow frames (map_screen_bottom_arrows.sti): grayed, normal.
UP_GRAYED, UP_NORMAL = 11, 4
DOWN_GRAYED, DOWN_NORMAL = 12, 5
# The fixture trigger's lines (tests/full_engine_coop_installed_entry.cpp PollMessageSeed).
LINES = 12
# Stock's double-click window (DBL_CLK_TIME, 300 ms) with a margin.
DOUBLE_CLICK_SECONDS = 0.4
TRIGGER = "messages-trigger.txt"
SEEDED = "[co-op entry test] messages seeded: {}"
LONG_TEXT = ("Co-op test long line: the map's message list wraps a message wider than its column into rows, as "
             "stock's MapScreenMessage does, so this one, long enough at every resolution, takes more than one row.")


def short_line(number):
    return f"Co-op test line {number} of {LINES}"


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--client-resolution", type=int,
                        help="evidence only: the clients' SCREEN_RESOLUTION (Ja2/local.h ids, e.g. 0 640x480, "
                             "2 800x600, 5 1024x768) instead of the installed Ja2.ini's")
    parser.add_argument("--screenshot", action="store_true",
                        help="evidence only: save the scrolling player's frame with the list a page up")
    parser.add_argument("--miss-arrow", action="store_true",
                        help="negative control: click just beside the up arrow instead of on it")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.client_resolution is not None and not 0 <= args.client_resolution <= 30:
        parser.error("the client resolution must be a Ja2/local.h id")
    return args


def last_first(rows, shown):
    """The list's top row at its end."""
    return max(0, rows - shown)


def arrow_frames(first, rows, shown):
    """Stock's arrow frames for a top row (EnableDisableMessageScrollButtonsAndRegions)."""
    scrolls = rows > shown
    return (UP_NORMAL if scrolls and first > 0 else UP_GRAYED,
            DOWN_NORMAL if scrolls and first + shown < rows else DOWN_GRAYED)


def slider_y(bar, first, rows, shown):
    """Where stock draws the slider (DisplayScrollBarSlider), or -1 without one."""
    top, height, slider = bar
    if rows <= shown:
        return -1
    return top + (height - slider) * first // (rows - shown)


def bar_index(offset, bar, rows, shown):
    """The top row a press `offset` pixels down the bar gives (MapScreenMessageScrollBarCallBack)."""
    _, height, slider = bar
    end, run = last_first(rows, shown), height - slider
    if offset < slider // 2:
        return 0
    if offset >= height - slider // 2:
        return end
    return ((offset - slider // 2) * end + run // 2) // run


def inside(rect, point):
    x, y, width, height = rect
    return x <= point[0] < x + width and y <= point[1] < y + height


def drawn_as(value, first, shown):
    """The panel drew the list from `first`: its rows, the arrows' frames and the slider."""
    rows = value["rows"]
    return value["first"] == first and len(value["messages"]) == min(shown, rows - first) and \
        (value["up_frame"], value["down_frame"]) == arrow_frames(first, rows, shown) and \
        value["slider_y"] == slider_y(value["bar"], first, rows, shown)


def fits(value):
    """Every drawn row shows whole: no wider than the width from the list's text column to its clip, which is
    stock's 685 in the wide layout and the interface width less 350 in the others."""
    width = value["text_width"]
    return width in (685, value["panel_rect"][2] - 350) and len(value["row_widths"]) == len(value["messages"]) and \
        all(0 < row <= width for row in value["row_widths"])


def at_end(value, shown):
    rows = value["rows"]
    return rows > shown and value["messages"] and value["messages"][-1] == short_line(LINES) and \
        drawn_as(value, last_first(rows, shown), shown)


def long_line_rows(messages):
    """The rows the long line took in a drawn list, or None when its start is not shown."""
    starts = [index for index, text in enumerate(messages) if text.startswith("Co-op test long line:")]
    if len(starts) != 1:
        return None
    rows = []
    for text in messages[starts[0]:]:
        if text == short_line(1):
            return rows
        rows.append(text)
    return None


def panel(probe, guard, deadline, predicate, what, within=20):
    """The panel as last drawn, once `predicate` holds for it."""
    return wait_map(probe, guard, deadline, A9, lambda value: value["shown"] and predicate(value["panel"]),
                    what, within)["panel"]


def map_hold(probe, guard, deadline, x, y, button, repeats):
    reply = probe.receive(probe.send("MAP_HOLD", x, y, button, repeats), ("map_hold", "error"), deadline, guard)
    if reply.get("kind") != "map_hold" or not reply.get("queued"):
        raise SmokeFailure(f"the client refused MAP_HOLD at ({x}, {y}): {reply}")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("map messages probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-map-messages-"))
    print(f"Installed map messages logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
        if name != "server" and args.client_resolution is not None:
            set_resolution(run / name / ja2_ini.name, args.client_resolution)
    evidence = {"qualification_scope": "stock_strategic_map_message_list", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "negative_control": args.miss_arrow,
                "passed": False}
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
        leg = Leg(server, clients, run, timeout, evidence.setdefault("leg", {}))
        evidence["starter"] = leg.win_here()
        wait_shared(leg.probes, leg.guard, timeout, lambda value: value["campaign"][0]["phase"] == STRATEGIC)
        # Both players are readmitted after the victory's checkpoint (win_here), so every line reaches them.
        (run / "server" / TRIGGER).write_text(f"{LINES}\n", encoding="utf-8")
        wait_for_marker(server, SEEDED.format(LINES), timeout)
        deadline = time.monotonic() + timeout

        # Both lists hold every line, end on the last one, and drew their end:
        # the up arrow working, the down arrow grayed, the slider at the foot.
        ends = []
        for index, probe in enumerate(leg.probes):
            value = panel(probe, leg.guard, deadline,
                          lambda value: value["rows"] > len(value["messages"]) >= 6 and
                          at_end(value, len(value["messages"])),
                          f"the seeded lines at the end of {['client-a', 'client-b'][index]}'s list")
            shown = len(value["messages"])
            newest = [short_line(number) for number in range(LINES - shown + 1, LINES + 1)]
            if value["messages"] != newest:
                raise SmokeFailure(f"the list's last rows are not the newest lines: {value['messages']}")
            if not fits(value):
                raise SmokeFailure(f"a row is wider than the list shows: {value['text_width']} {value['row_widths']}")
            ends.append(value)
        shown = len(ends[0]["messages"])
        actor, other = leg.probes[0], leg.probes[1]
        rows = ends[0]["rows"]
        end = last_first(rows, shown)
        evidence["list"] = {"shown": shown, "rows": [value["rows"] for value in ends],
                            "history_lines": [value["history_lines"] for value in ends],
                            "bar": ends[0]["bar"], "up_rect": ends[0]["up_rect"], "down_rect": ends[0]["down_rect"],
                            "bar_rect": ends[0]["bar_rect"], "list_rect": ends[0]["list_rect"]}
        up, down = middle(ends[0]["up_rect"]), middle(ends[0]["down_rect"])
        steps = evidence.setdefault("steps", [])

        def step(name, act, first):
            act()
            value = panel(actor, leg.guard, deadline, lambda value: drawn_as(value, first, shown),
                          f"the list's top row at {first} after {name}")
            steps.append({"step": name, "first": value["first"], "up_frame": value["up_frame"],
                          "down_frame": value["down_frame"], "slider_y": value["slider_y"]})
            return value

        # 1. The up arrow: a click scrolls a line, a right click a page.
        target = [ends[0]["up_rect"][0] - 3, up[1]] if args.miss_arrow else up
        step("a click on the up arrow", lambda: click(actor, leg.guard, deadline, *target, "LEFT"), end - 1)
        paged = step("a right click on the up arrow", lambda: click(actor, leg.guard, deadline, *up, "RIGHT"),
                     max(0, end - 1 - shown))
        wrapped = long_line_rows(paged["messages"])
        if wrapped is None or len(wrapped) < 2 or " ".join(wrapped) != LONG_TEXT:
            raise SmokeFailure(f"the long line is not shown wrapped into rows that join back into it: {paged['messages']}")
        if not fits(paged):
            raise SmokeFailure(f"a wrapped row is wider than the list shows: {paged['text_width']} {paged['row_widths']}")
        evidence["long_line_rows"] = wrapped
        evidence["text_width"] = paged["text_width"]
        evidence["widest_row"] = max(paged["row_widths"])
        if args.screenshot:
            screenshot(actor, leg.guard, deadline)

        # 2. The down arrow held: a line at once, another on release. Stock's
        # input turns a left release within DBL_CLK_TIME (300 ms, sgp/input.h)
        # of the last one into a release and a double click, which MAP_HOLD
        # reports as not queued; the hold waits that window out after step 1's
        # left click.
        before = paged["first"]
        time.sleep(DOUBLE_CLICK_SECONDS)
        map_hold(actor, leg.guard, deadline, *down, "LEFT", 3)
        held = panel(actor, leg.guard, deadline,
                     lambda value: value["first"] != before and drawn_as(value, value["first"], shown),
                     "the list moved by the held down arrow")
        if not 2 <= held["first"] - before <= 4:
            raise SmokeFailure(f"the held down arrow scrolled {held['first'] - before} rows, not a line at once and "
                               f"one on release (2, up to 4 if a frame took over 100 ms)")
        steps.append({"step": "the down arrow held for 3 repeats", "first": held["first"], "moved": held["first"] - before})

        # 3. The slider bar: its top, its foot, its middle.
        bar, bar_rect = ends[0]["bar"], ends[0]["bar_rect"]
        column = middle(bar_rect)[0]
        presses = [("the bar's top", 2), ("the bar's foot", bar[1] - 2), ("the bar's middle", bar[1] // 2)]
        for name, offset in presses:
            point = [column, bar[0] + offset]
            if not inside(bar_rect, point) or inside(ends[0]["up_rect"], point) or inside(ends[0]["down_rect"], point):
                raise SmokeFailure(f"{name} at {point} is not on the bar alone: {evidence['list']}")
            step(f"a press at {name}", lambda point=point: click(actor, leg.guard, deadline, *point, "LEFT"),
                 bar_index(offset, bar, rows, shown))
        middle_first = bar_index(bar[1] // 2, bar, rows, shown)

        # 4. The wheel over the list: a line one way, then back.
        spot = middle(ends[0]["list_rect"])
        wheel(actor, leg.guard, deadline, *spot, "UP")
        rolled = panel(actor, leg.guard, deadline,
                       lambda value: abs(value["first"] - middle_first) == 1 and drawn_as(value, value["first"], shown),
                       "the wheel's line")
        evidence["wheel_up_scrolls_up"] = rolled["first"] < middle_first
        step("the wheel back", lambda: wheel(actor, leg.guard, deadline, *spot, "DOWN"), middle_first)

        # 5. Stock's keys.
        step("Home", lambda: map_key(actor, leg.guard, deadline, "HOME"), 0)
        step("Shift+PgDn", lambda: map_key(actor, leg.guard, deadline, "SHIFT_PGDN"), min(end, shown))
        step("End", lambda: map_key(actor, leg.guard, deadline, "END"), end)
        step("Shift+PgUp", lambda: map_key(actor, leg.guard, deadline, "SHIFT_PGUP"), max(0, end - shown))

        # 6. Stock's Up and Down arrows (S5b): a line each way, from the end.
        step("End again", lambda: map_key(actor, leg.guard, deadline, "END"), end)
        step("the Up arrow", lambda: map_key(actor, leg.guard, deadline, "UP"), end - 1)
        step("the Down arrow", lambda: map_key(actor, leg.guard, deadline, "DOWN"), end)

        # The other player's list never moved.
        stayed = panel(other, leg.guard, deadline, lambda value: at_end(value, shown), "the other player's list at its end")
        evidence["other_first"] = stayed["first"]

        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        print(f"PASS: both clients listed the {LINES} seeded lines at the end of stock's map message list "
              f"({shown} rows shown of {rows}), the long line in {len(wrapped)} rows; the up arrow scrolled a line "
              f"and a page, the held down arrow {held['first'] - before} rows, the bar's top, foot and middle "
              f"jumped to rows 0, {end} and {middle_first}, the wheel a line each way, Home, Shift+PgDn, End "
              f"and Shift+PgUp worked and the Up and Down arrows a line each, each drawn with stock's arrows and slider; the other player's list stayed "
              f"at its end.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed map messages failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "map-messages-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
