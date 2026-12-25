#!/usr/bin/env python3
"""Installed strategic-map team list probe (S2a): stock's team list beside the co-op client's map.

After the starter victory at A9, with both players back on the map, both clients list the team in
stock's list beside the map: a row per merc in stock's order (the team's slot order sorted by
name, stock's map-entry rebuild), each with the merc's nickname, assignment, location and
departure, and the status text in stock's character panel box beside the list. One player then
works the list the stock ways, each step checked on the list's state and on what the list and the
map drew:
1. the mouse over a row lights the row white;
2. a click on a map sector selects it (the map's yellow box there); a click on a merc's name then
   selects the merc (the row's arrow) and the merc's sector (the box back on A9, that sector's mercs
   in yellow);
3. the name sort button twice: the list in name order, then reversed; with Alt: by soldier id,
   each order as stock's exchange sort leaves it (ported here), the selected merc kept;
4. a click on a merc's destination starts the merc's squad's route plot: the squad's rows getting
   the route (light blue, arrows, the destination glow); a right click there ends the plot;
5. with A10 selected, stock's Right arrow a full turn through the list and the Left arrow a full
   turn back (S5b: GoToNextCharacterInList, GoToPrevCharacterInList; they ordered travel before):
   each press selects the next or previous merc, wrapping at the ends, keeps A10 selected (stock's
   ChangeSelectedInfoChar leaves the sector) and sends no order; the Tactical button's squad
   follows the merc. With stock's assignment menu open the Right arrow still steps (stock's key
   handler does not check the menus), and the menu stays open for the merc it opened for. Then
   PgDn, PgUp and PgDn select the last merc, the first and the last again
   (GoToLastCharacterInList, GoToFirstCharacterInList).
The other player's list keeps its own order and selection: the list is each player's own view.
Queued Screen input, not physical OS input or pixels. --miss-row is the negative control: the name
click lands on the first empty row below the team, and the selection does not move.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_assign_menu import NONE as NO_BOX, close_with_escape, open_menu
from full_engine_coop_installed_campaign import end_map_note, query, wait_shared
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_drassen_leg import A9, STRATEGIC, Leg
from full_engine_coop_installed_map_time import map_key, middle
from full_engine_coop_installed_map_travel import mouse_at, screenshot, set_resolution, wait_map
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
# The list's sort methods (FullEngineCoopClientMapTeam::Sort) and its parts' order in the MAP reply's cells.
NAME, ASSIGNMENT, SLEEP, LOCATION, DESTINATION, DEPARTURE, ID = range(7)
NAME_CELL, ASSIGNMENT_CELL, SLEEP_CELL, LOCATION_CELL, DESTINATION_CELL, DEPARTURE_CELL = range(6)
# Stock's font colours (Utils/Font Control.h; mapscreen.cpp FONT_MAP_DKYELLOW; 5 for a merc elsewhere).
FONT_WHITE, FONT_YELLOW, FONT_DKYELLOW, FONT_LTBLUE, ELSEWHERE = 208, 145, 170, 71, 5
# The sort buttons' pictures at rest (AddTeamPanelSortButtonsForMapScreen).
SORT_FRAMES = [0, 1, 5, 2, 3, 4]
ON_DUTY, VEHICLE = 40, 43
A10 = [10, 1]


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
                        help="evidence only: save the working player's frame with the squad's plot started")
    parser.add_argument("--miss-row", action="store_true",
                        help="negative control: click the first empty row below the team instead of a merc's name")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.client_resolution is not None and not 0 <= args.client_resolution <= 30:
        parser.error("the client resolution must be a Ja2/local.h id")
    return args


def stock_sort(order, members, method, reverse):
    """SortListOfMercsInTeamPanel as the client runs it (FullEngineCoopClientMapTeam::SortList): for
    each entry, every earlier entry that compares after it trades places with it. The name test
    reads each place's current occupant; the keyed sorts keep the key read before the inner loop."""
    by_actor = {tuple(member["actor"]): member for member in members}
    rows = [by_actor[tuple(actor)] for actor in order]
    for i in range(1, len(rows)):
        if method == NAME:
            for a in range(i):
                first, second = rows[a]["name"], rows[i]["name"]
                if (reverse and first < second) or (not reverse and first > second):
                    rows[i], rows[a] = rows[a], rows[i]
        elif method == ID:
            mine = rows[i]["actor"][0]
            for a in range(i):
                other = rows[a]["actor"][0]
                if (not reverse and other > mine) or (reverse and other < mine):
                    rows[i], rows[a] = rows[a], rows[i]
        else:
            raise ValueError(f"the probe ports only the name and id sorts, not {method}")
    return [list(row["actor"]) for row in rows]


def rebuilt(members):
    """ReBuildCharactersList: the team in slot order, then the name sort, never reversed."""
    slots = sorted((member["actor"] for member in members), key=lambda actor: actor[0])
    return stock_sort(slots, members, NAME, False)


def cell(team, part, row):
    """Row `row`'s cell for `part`, from the first two rows' cells a row's pitch apart."""
    first, second = team["cells"][0][part], team["cells"][1][part]
    pitch = second[1] - first[1]
    return [first[0], first[1] + row * pitch, first[2], first[3]]


def overlaps(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def sector_colour(member, selected):
    """DisplayCharacterList's colour for a merc in the selected sector or elsewhere (not hovered, not plotted)."""
    if member["sector"] != selected:
        return ELSEWHERE
    return FONT_YELLOW if member["assignment"] < ON_DUTY or member["assignment"] == VEHICLE else FONT_DKYELLOW


def squad_of(groups, actor):
    for group in groups["groups"]:
        if any([member["slot"], member["inc"]] == actor for member in group["members"]):
            return [group["slot"], group["inc"]], [[member["slot"], member["inc"]] for member in group["members"]]
    return None, []


def listed(value):
    """The list's rows as drawn agree with its order: the names of the merc in each place."""
    team = value["team"]
    names = {tuple(member["actor"]): member["name"] for member in team["members"]}
    shown = min(team["count"], team["shown_rows"])
    return (team["shown"] and len(team["rows"]) == shown and
            all(team["rows"][row]["name"] == names.get(tuple(team["order"][row])) for row in range(shown)))


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("map team probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-map-team-"))
    print(f"Installed map team logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
        if name != "server" and args.client_resolution is not None:
            set_resolution(run / name / ja2_ini.name, args.client_resolution)
    evidence = {"qualification_scope": "stock_strategic_map_team_list", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "negative_control": args.miss_row,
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
        shared = wait_shared(leg.probes, leg.guard, timeout, lambda value: value["campaign"][0]["phase"] == STRATEGIC)
        groups = shared["groups"][0]
        deadline = time.monotonic() + timeout

        def team_of(probe, predicate, what, within=20):
            return wait_map(probe, leg.guard, deadline, A9,
                            lambda value: value["shown"] and value["team"]["shown"] and predicate(value), what, within)

        # Both lists hold the whole team in stock's rebuilt order, drawn as listed, beside the map and
        # under the status text's box, with the sort buttons at rest and the first merc selected.
        opened = []
        for index, probe in enumerate(leg.probes):
            value = team_of(probe, lambda value: value["team"]["count"] == len(value["team"]["members"]) > 0 and
                            listed(value), f"the team listed on {['client-a', 'client-b'][index]}'s map")
            team = value["team"]
            if team["order"] != rebuilt(team["members"]):
                raise SmokeFailure(f"the list is not in stock's rebuilt order: {team['order']} {team['members']}")
            if any(not member["name"] for member in team["members"]):
                raise SmokeFailure(f"a merc has no name in the list: {team['members']}")
            if team["sort_frames"] != SORT_FRAMES or team["method"] != NAME or not team["ascending"]:
                raise SmokeFailure(f"the sort buttons are not stock's at rest: {team}")
            if team["selected_row"] != 0 or team["selected_sector"] != A9 + [0]:
                raise SmokeFailure(f"the map did not open on the first merc and the default sector: {team}")
            if not value["selected"]["shown"] or [value["selected"]["x"], value["selected"]["y"]] != A9:
                raise SmokeFailure(f"the map did not draw the selected sector's box on A9: {value['selected']}")
            if overlaps(team["region"], team["status_box"]) or team["status_box"][2] <= 0:
                raise SmokeFailure(f"the status text's box is not beside the list: {team['region']} {team['status_box']}")
            for row, line in enumerate(team["rows"]):
                member = next(member for member in team["members"] if member["actor"] == team["order"][row])
                if line["location"] != "A9" or not line["assignment"] or not line["departure"]:
                    raise SmokeFailure(f"row {row} does not show stock's columns: {line}")
                wanted = FONT_WHITE if row == team["hovered"] else sector_colour(member, A9 + [0])
                if line["colour"] != wanted or line["arrow"] != (row == 0):
                    raise SmokeFailure(f"row {row} is not in stock's colour or arrows: {line} {member}")
            opened.append(value)
        team = opened[0]["team"]
        actor, other = leg.probes[0], leg.probes[1]
        members = team["members"]
        count = team["count"]
        evidence["list"] = {"count": count, "order": team["order"], "names": [row["name"] for row in team["rows"]],
                            "rows": team["rows"], "region": team["region"], "status_box": team["status_box"],
                            "cells": team["cells"], "sort_rects": team["sort_rects"]}
        steps = evidence.setdefault("steps", [])

        # 1. The mouse over a row lights it.
        hover_row = min(1, count - 1)
        mouse_at(actor, leg.guard, deadline, middle(cell(team, ASSIGNMENT_CELL, hover_row)))
        lit = team_of(actor, lambda value: value["team"]["hovered"] == hover_row and
                      value["team"]["rows"][hover_row]["colour"] == FONT_WHITE, f"row {hover_row} lit under the mouse")
        steps.append({"step": "the mouse over a row", "row": hover_row, "colour": lit["team"]["rows"][hover_row]["colour"]})

        # 2. A map sector, then a merc's name.
        target = wait_map(actor, leg.guard, deadline, A10, lambda value: value["centre"][0] >= 0, "A10 on the screen")
        click(actor, leg.guard, deadline, *target["centre"], "LEFT")
        moved = team_of(actor, lambda value: value["team"]["selected_sector"] == A10 + [0] and value["selected"]["shown"] and
                        [value["selected"]["x"], value["selected"]["y"]] == A10 and not value["plotting"],
                        "the map click's sector selected")
        if any(line["colour"] != ELSEWHERE for line in moved["team"]["rows"]):
            raise SmokeFailure(f"the mercs away from the selected sector are not in stock's colour: {moved['team']['rows']}")
        steps.append({"step": "a click on A10", "selected_sector": moved["team"]["selected_sector"]})
        name_row = count - 1
        chosen = team["order"][name_row]
        aim = cell(team, NAME_CELL, count) if args.miss_row else cell(team, NAME_CELL, name_row)
        click(actor, leg.guard, deadline, *middle(aim), "LEFT")
        named = team_of(actor, lambda value: value["team"]["selected_row"] == name_row and
                        value["team"]["selected_sector"] == A9 + [0] and value["selected"]["shown"] and
                        [value["selected"]["x"], value["selected"]["y"]] == A9, f"the click on row {name_row}'s name")
        for row, line in enumerate(named["team"]["rows"]):
            member = next(member for member in members if member["actor"] == named["team"]["order"][row])
            wanted = FONT_WHITE if row == named["team"]["hovered"] else sector_colour(member, A9 + [0])
            if line["colour"] != wanted or line["arrow"] != (row == name_row):
                raise SmokeFailure(f"row {row} after the name click: {line}, wanted colour {wanted}")
        steps.append({"step": "a click on a merc's name", "row": name_row, "actor": chosen})

        # 3. The name sort twice, then with Alt.
        def sort(button, alt, method, ascending, expected, name):
            click(actor, leg.guard, deadline, *middle(team["sort_rects"][button]), "LEFT", alt=alt)
            value = team_of(actor, lambda value: value["team"]["method"] == method and
                            value["team"]["ascending"] == ascending and value["team"]["order"] == expected and
                            listed(value), name)
            if value["team"]["order"][value["team"]["selected_row"]] != chosen:
                raise SmokeFailure(f"{name} lost the selected merc: {value['team']}")
            if value["team"]["sort_frames"] != SORT_FRAMES:
                raise SmokeFailure(f"{name} left a sort button pressed: {value['team']['sort_frames']}")
            steps.append({"step": name, "order": value["team"]["order"], "selected_row": value["team"]["selected_row"]})
            return value["team"]["order"]

        order = sort(NAME, False, NAME, False, stock_sort(team["order"], members, NAME, False), "the name button")
        order = sort(NAME, False, NAME, True, stock_sort(order, members, NAME, True), "the name button again")
        order = sort(NAME, True, ID, True, stock_sort(order, members, ID, True), "Alt and the name button")

        # 4. A merc's destination starts the squad's plot; a right click there ends it.
        plot_row = order.index(chosen)
        squad, squad_members = squad_of(groups, chosen)
        if squad is None:
            raise SmokeFailure(f"merc {chosen} is in no squad: {groups}")
        spot = middle(cell(team, DESTINATION_CELL, plot_row))
        click(actor, leg.guard, deadline, *spot, "LEFT")
        plotted = team_of(actor, lambda value: value["plotting"] and value["group"] == squad and
                          value["team"]["destination_line"] == plot_row and 0 <= value["team"]["drawn_glow"] <= 10,
                          "the destination click's plot")
        for row, line in enumerate(plotted["team"]["rows"]):
            in_squad = plotted["team"]["order"][row] in squad_members
            member = next(member for member in members if member["actor"] == plotted["team"]["order"][row])
            wanted = (FONT_WHITE if row == plotted["team"]["hovered"] else FONT_LTBLUE if in_squad
                      else sector_colour(member, A9 + [0]))
            if line["glow"] != in_squad or line["arrow"] != (in_squad or row == plot_row) or line["colour"] != wanted:
                raise SmokeFailure(f"row {row} while the squad's route is plotted: {line}, wanted colour {wanted}")
        if plotted["selected"]["shown"]:
            raise SmokeFailure(f"the map shows the selected sector while a route is plotted: {plotted['selected']}")
        steps.append({"step": "a click on a merc's destination", "row": plot_row, "squad": squad,
                      "glowing": [row for row, line in enumerate(plotted["team"]["rows"]) if line["glow"]]})
        if args.screenshot:
            screenshot(actor, leg.guard, deadline)
        click(actor, leg.guard, deadline, *spot, "RIGHT")
        ended = team_of(actor, lambda value: not value["plotting"] and
                        [row for row, line in enumerate(value["team"]["rows"]) if line["glow"]] == [plot_row],
                        "the right click's end of the plot (the hovered destination still glowing)")
        mouse_at(actor, leg.guard, deadline, middle(team["status_box"]))
        away = team_of(actor, lambda value: value["team"]["destination_line"] == -1 and
                       not any(line["glow"] for line in value["team"]["rows"]), "no glow with the mouse away")
        steps.append({"step": "a right click on the destination", "plotting": ended["plotting"],
                      "destination_line": away["team"]["destination_line"]})

        # 5. Stock's Left and Right arrows (S5b): a full turn each way from A10.
        if count < 2:
            raise SmokeFailure(f"the arrows need two mercs to step between: {team}")
        # The ended plot's message ("Destination unchanged.") would take the click.
        end_map_note(actor, A10, deadline, leg.guard)
        target = wait_map(actor, leg.guard, deadline, A10, lambda value: value["centre"][0] >= 0, "A10 on the screen")
        click(actor, leg.guard, deadline, *target["centre"], "LEFT")
        start = team_of(actor, lambda value: value["team"]["selected_sector"] == A10 + [0] and not value["plotting"],
                        "A10 selected before the arrows")
        ui_before = query(actor, "CAMPAIGN_UI", "campaign_ui", deadline, leg.guard)
        row, walked = start["team"]["selected_row"], []
        for name in ["RIGHT"] * count + ["LEFT"] * count:
            if name == "RIGHT":
                row = (row + 1) % count if row >= 0 else 0
            else:
                row = (row - 1) % count if row >= 0 else count - 1
            map_key(actor, leg.guard, deadline, name)
            stepped = team_of(actor, lambda value, row=row: value["team"]["selected_row"] == row and listed(value) and
                              value["team"]["selected_sector"] == A10 + [0] and not value["plotting"],
                              f"the {name} arrow's merc at row {row} with A10 still selected")
            if any(line["arrow"] != (index == row) for index, line in enumerate(stepped["team"]["rows"])):
                raise SmokeFailure(f"the {name} arrow left the rows' arrows off the selected merc: {stepped['team']['rows']}")
            walked.append(row)
        ui_after = query(actor, "CAMPAIGN_UI", "campaign_ui", deadline, leg.guard)
        if (ui_after["action_pending"] or ui_after["action_result"] != ui_before["action_result"] or
                ui_after["time_pending"]):
            raise SmokeFailure(f"the arrows sent an order: {ui_before} -> {ui_after}")
        squad, _ = squad_of(groups, stepped["team"]["order"][row])
        if squad is None or ui_after["selected"] != squad:
            raise SmokeFailure(f"the Tactical button's squad {ui_after['selected']} does not follow the merc at row {row}")
        steps.append({"step": "the Right arrow a full turn, then the Left arrow", "start": start["team"]["selected_row"],
                      "rows": walked, "squad": squad})
        menu_merc = stepped["team"]["order"][row]
        menu, _ = open_menu(actor, leg.guard, deadline, menu_merc)
        menu_row = menu["team"]["selected_row"]
        map_key(actor, leg.guard, deadline, "RIGHT")
        under = team_of(actor, lambda value: value["team"]["selected_row"] == (menu_row + 1) % count and
                        value["assign"]["first"] != NO_BOX and value["assign"]["merc"] == menu_merc,
                        "the Right arrow's merc with the assignment menu still open for its merc")
        close_with_escape(actor, leg.guard, deadline, "the assignment menu closed by Esc")
        steps.append({"step": "the Right arrow with the assignment menu open", "menu_merc": menu_merc,
                      "from_row": menu_row, "to_row": under["team"]["selected_row"]})
        # PgDn, PgUp, PgDn: at least two of the three move, wherever Right left the selection.
        for name, wanted in (("PGDN", count - 1), ("PGUP", 0), ("PGDN", count - 1)):
            map_key(actor, leg.guard, deadline, name)
            paged = team_of(actor, lambda value, wanted=wanted: value["team"]["selected_row"] == wanted and
                            value["team"]["selected_sector"] == A10 + [0] and not value["plotting"],
                            f"{name}'s merc at row {wanted} with A10 still selected")
            steps.append({"step": name, "row": paged["team"]["selected_row"]})

        # The other player's list never moved.
        kept = team_of(other, lambda value: value["team"]["order"] == opened[1]["team"]["order"] and
                       value["team"]["selected_row"] == 0 and value["team"]["selected_sector"] == A9 + [0],
                       "the other player's list as it opened")
        evidence["other"] = {"order": kept["team"]["order"], "selected_row": kept["team"]["selected_row"]}

        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        print(f"PASS: both clients listed the {count} mercs in stock's team list beside the map, in stock's rebuilt "
              f"order with stock's columns and colours; the mouse lit row {hover_row}; a click on A10 selected it and "
              f"a click on row {name_row}'s name selected the merc and A9; the name button sorted by name and reversed "
              f"it, and Alt with it by soldier id, the selected merc kept; a click on the merc's destination plotted "
              f"the squad's route ({len(squad_members)} rows glowing) and a right click ended it; the Right and Left "
              f"arrows stepped through rows {walked} with A10 kept and no order sent, and the Right arrow stepped "
              f"with the assignment menu open, the menu kept for its merc; PgDn and PgUp selected the last and the "
              f"first merc; the other player's list kept its own order and selection.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed map team failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "map-team-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
