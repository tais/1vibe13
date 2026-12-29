#!/usr/bin/env python3
"""Installed strategic-map filters probe (S6a): stock's filter buttons.

After the starter victory at A9 both clients show the stock strategic map with
stock's six filter buttons (Towns, Mines, Teams, Militia, Airspace, Items) and
beside them its weather and intel at stock's places: on the map's frame, or in the bottom panel in the 1280x720
layout. The filters are each player's own view:
1. both clients start at stock's new-game defaults: Towns and Teams on (their
   "on" pictures), the rest off, none hatched: Militia works once the
   server's map record (M1b) is known, Mines, Airspace and Items once its page
   about the country is; four squad boxes at A9, the town names and the
   shading of the unvisited country drawn;
2. client A's left press on the Teams button turns Teams off: its off
   picture, no squad boxes; client B's map is unchanged;
3. a second press turns it on again, with the four boxes;
4. stock's W key turns Towns off (no town names) and on again;
5. stock's M key turns Mines on and Towns off, and draws the mines; a press on
   the Items button turns every other filter off; stock's A key goes through
   airspace and the coloured SAM sites back to normal; the weather button and
   stock's Q key show the weather and the intel map in turn, each with stock's
   words about it the first time, no other filter on, and the letter for the
   rebels marked on the intel map; the information box of its sector then says
   so; a right click on A9
   opens stock's sector information box, and a click on its Exit closes it;
   then, in airspace, a click on the bullseye and one on a free sector next to
   it move the landing zone, both players read stock's line about it, and a
   second pair of clicks moves it back;
6. with Teams off (stock's T key), the move box of A9 starts the squad's route
   and turns Teams on, as stock's map click does; a right click cancels the plot;
7. (M1b) in the fresh campaign nobody has militia: client A's press on the
   Militia button turns Militia on and Teams off, draws no militia box and
   puts up stock's no-militia note in the middle of the map; Esc ends it
   (Militia stays on) and client B shows neither; Z turns Militia off and on
   again, the note comes back and goes after stock's 5,350 ms; T turns Teams
   on and Militia off;
8. (M1b) Militia on during a route plot ends the plot: stock's "Destination
   unchanged." stands there and no note about militia (stock's
   CheckIfPlottingForCharacterWhileAirCraft), plotting or waiting for the
   confirming click; the click that would have confirmed sends no travel order;
9. (M1b) every end of a plot puts that message in the note's place, as stock's
   AbortMovementPlottingMode does: with the note up, a merc's destination in
   the team list starts the squad's plot and leaves the note (stock's
   TeamListDestinationRegionBtnCallBack), then Space (a time key, stock's
   CommonTimeCompressionChecks) and, in a second plot, a right click off the
   map each end the plot and the note. With stock's assignment menu open,
   Esc ends the note first and leaves the menu (stock's Esc chain), and a
   second Esc closes the menu. Last, the Tactical button leaves the note to
   the map's going (stock's exit buttons leave the message to EndMapScreen).
Queued Screen input, not physical OS input or pixels. --miss-button is the
negative control for step 2: the press lands one pixel left of the Teams
button and the filter stays on. --miss-militia is the one for step 7: the
press lands one pixel left of the Militia button and the filter stays off.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import query, start_plot, wait_shared
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_assign_menu import NONE as NO_BOX
from full_engine_coop_installed_drassen_leg import A9, STRATEGIC, Leg
from full_engine_coop_installed_map_team import ASSIGNMENT_CELL, DESTINATION_CELL, cell
from full_engine_coop_installed_map_time import map_key, middle
from full_engine_coop_installed_map_travel import centre, screenshot, set_resolution, wait_map
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
# Stock's filter buttons in FullEngineCoopClientMapFilter's order, and their
# frames in map_border_buttons.sti (CreateButtonsForMapBorder): off, on.
# The installed options have no disease, so its button is not there: frame 0.
FILTERS = ("towns", "mines", "teams", "militia", "airspace", "items", "disease", "weather", "intel")
OFF_FRAMES, ON_FRAMES = (5, 4, 3, 8, 2, 1, 0, 37, 39), (14, 13, 12, 17, 11, 10, 0, 38, 40)
# None is hatched once the server's map record (M1b, Militia) and its page about
# the country (Mines, Airspace, Items; Weather and Intel within seconds) are known.
HATCHED = [False] * len(FILTERS)
SQUAD_BOXES = 4
# Stock's notes when Militia turns on without militia (ToggleShowMilitiaMode):
# pMapErrorString[28] while someone trains town militia, zMarksMapScreenText[1]
# otherwise (i18n/_EnglishText.cpp:4758 and 6313; two spaces after "militia.").
TRAINING_LINE = "Militia will not appear until they have finished training."
NO_MILITIA_LINE = "You have no militia.  You need to train town residents in order to have a town militia."
# Stock's words when a plot ends without a new route (pMapPlotStrings[2]).
UNCHANGED_LINE = "Destination unchanged."
# Stock's time for a map message: 1000 ms and 50 ms per character (CalcUIMessageDuration).
NO_MILITIA_SECONDS = (1000 + 50 * len(NO_MILITIA_LINE)) / 1000
# A sector next to the squad's for a plot's destination (as the map travel probe's detour).
PLOT_TO = [10, 2]
# Stock's words for the landing zone (pBullseyeStrings[0] and the start of [1]), and the sectors around A9 it may
# go to: the first one whose airspace is not the enemy's.
LANDING_CHOOSE = "Click on the sector where you would like the mercs to arrive instead."
LANDING_MOVED = "OK.  Arriving mercs will be dropped off in "
LANDING_TO = ([10, 1], [8, 1], [9, 2], [10, 2])
# Stock's words when the weather and the intel map show for the first time
# (zMarksMapScreenText[26] and [27]), and its label in the information box
# (pwMiscSectorStrings[8]). Who takes the letter for the rebels lives in A10.
WEATHER_LINE = ("This view shows current weather. No colour=Sunny. CYAN=Rain. BLUE=Thunderstorm. "
                "ORANGE=Sandstorm. WHITE=Snow.")
INTEL_LINE = ("This view shows which sectors relevant what ongoing quests. Some data bought with intel "
              "is also shown here.")
INTEL_LABEL = "Additional Intel:"
A10 = [10, 1]


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--client-resolution", type=int,
                        help="the clients' SCREEN_RESOLUTION (Ja2/local.h id: 0 is 640x480, 4 is 1280x720, "
                             "8 is 1366x768); default: the installed Ja2.ini's")
    parser.add_argument("--screenshot", action="store_true",
                        help="client A saves screenshots of the defaults and of Teams off")
    parser.add_argument("--miss-button", action="store_true",
                        help="negative control: press one pixel left of the Teams button")
    parser.add_argument("--miss-militia", action="store_true",
                        help="negative control: press one pixel left of the Militia button")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.client_resolution is not None and not 0 <= args.client_resolution <= 30:
        parser.error("the client resolution must be a Ja2/local.h id")
    return args


def frames(states):
    """The frames each filter's state should draw."""
    return [ON_FRAMES[index] if states.get(name) else OFF_FRAMES[index] for index, name in enumerate(FILTERS)]


def shows(states, boxes=None, labels=None):
    """A MAP predicate: the filters in `states` (airspace by its 0/1/2), the
    buttons drawn with their pictures and hatch, and the layers drawn."""
    def check(value):
        if not value["shown"] or value["panel"]["frames"] <= 0:
            return False
        filters = value["filters"]
        if any(bool(filters[name]) != bool(states.get(name)) for name in FILTERS):
            return False
        if value["panel"]["filter_frames"] != frames(states) or value["panel"]["filter_hatched"] != HATCHED:
            return False
        if boxes is not None and value["drawn_boxes"] != boxes:
            return False
        if labels is not None and not labels(value["town_labels"]):
            return False
        return True
    return check


def state(**changes):
    base = {"towns": True, "mines": False, "teams": True, "militia": False, "airspace": 0, "items": False,
            "weather": False, "intel": False}
    base.update(changes)
    return base


def militia_boxes(counts):
    """Stock's militia boxes per rank (green, regular, elite) for one sector's counts in the same order:
    elites first, then regulars, then greens, a 10x box per ten and a box per one, no place from 30 on
    (DrawTownMilitiaForcesOnMap, DrawMapBoxIcon)."""
    left, boxes = 30, [0, 0, 0]
    for rank in (2, 1, 0):
        boxes[rank] = min(left, counts[rank] // 10 + counts[rank] % 10)
        left -= boxes[rank]
    return boxes


def militia_note(value, text):
    """True when the MAP reply's militia note shows `text`; for `text=None`, true when no note shows."""
    note = value["militia"]["note"]
    return not note["shown"] if text is None else note["shown"] and note["text"] == text


def no_militia(value):
    """The map record is known with no militia anywhere and nobody training, and no militia box was drawn."""
    militia = value["militia"]
    return militia["known"] and not militia["any"] and not militia["training"] and militia["drawn"] == 0


def landing_at(sector, note, drawn):
    """A MAP predicate: the server's page has the zone in `sector`, the note starts so, and the map with airspace on
    draws the bullseye there (`drawn`; any other map draws none)."""
    def check(value):
        country, shown = value["country"], value["militia"]["note"]
        return (country["known"] and country["landing"] == sector and
                country["drawn"]["landing"] == (sector if drawn else [0, 0]) and
                shown["shown"] and shown["text"].startswith(note))
    return check


def plot_ended_unchanged(value):
    """No plot, and stock's word on it in the place of any other note (stock's abort)."""
    return not value["plotting"] and militia_note(value, UNCHANGED_LINE)


def note_left_to_the_map(value):
    """The map gone, and the note with it (or after its time while the server loaded the sector), not ended by
    the press that left the map."""
    return not value["shown"] and militia_note(value, None) and value["militia"]["note"]["ended"] in ("hidden", "timeout")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("map filters probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-map-filters-"))
    print(f"Installed map filters logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
        if name != "server" and args.client_resolution is not None:
            set_resolution(run / name / ja2_ini.name, args.client_resolution)
    evidence = {"qualification_scope": "stock_strategic_map_filters", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False,
                "negative_control": args.miss_button or args.miss_militia, "miss_militia": args.miss_militia,
                "client_resolution": args.client_resolution, "passed": False}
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
        wait_shared(leg.probes, leg.guard, timeout,
                    lambda value: value["campaign"][0]["phase"] == STRATEGIC and
                    not value["campaign"][0]["compression_active"])
        deadline = time.monotonic() + timeout
        a, b = leg.probes
        guard = leg.guard

        # 1. Stock's defaults on both clients.
        defaults = [wait_map(probe, guard, deadline, A9, shows(state(), SQUAD_BOXES, lambda count: count > 0),
                             f"stock's default filters on {name}")
                    for probe, name in ((a, "client-a"), (b, "client-b"))]
        evidence["defaults"] = {"frames": defaults[0]["panel"]["filter_frames"],
                                "hatched": defaults[0]["panel"]["filter_hatched"],
                                "boxes": defaults[0]["drawn_boxes"], "town_labels": defaults[0]["town_labels"],
                                "rects": {name: defaults[0]["panel"][f"{name}_rect"] for name in FILTERS}}
        if args.screenshot:
            screenshot(a, guard, deadline)
        labels = defaults[0]["town_labels"]

        # 2. Client A's press on the Teams button: Teams off on A only.
        teams = defaults[0]["panel"]["teams_rect"]
        point = [teams[0] - 1, teams[1] + teams[3] // 2] if args.miss_button else middle(teams)
        evidence["teams_press"] = point
        click(a, guard, deadline, *point, "LEFT")
        try:
            off = wait_map(a, guard, deadline, A9, shows(state(teams=False), 0, lambda count: count == labels),
                           "Teams off on client A: its off picture and no squad boxes", within=10)
        except SmokeFailure as error:
            raise SmokeFailure(f"the Teams button did not turn the filter off: {error}") from error
        evidence["teams_off"] = {"frames": off["panel"]["filter_frames"], "boxes": off["drawn_boxes"],
                                 "arrows": off["drawn_arrows"], "routes": off["drawn_routes"]}
        if args.screenshot:
            screenshot(a, guard, deadline)
        time.sleep(1.0)
        wait_map(b, guard, deadline, A9, shows(state(), SQUAD_BOXES), "client B's map unchanged (its own filters)")

        # 3. The second press turns Teams on again.
        click(a, guard, deadline, *point, "LEFT")
        wait_map(a, guard, deadline, A9, shows(state(), SQUAD_BOXES), "Teams on again with the four boxes")

        # 4. Stock's W key: Towns off, no names; W again: on.
        map_key(a, guard, deadline, "W")
        wait_map(a, guard, deadline, A9, shows(state(towns=False), SQUAD_BOXES, lambda count: count == 0),
                 "W: Towns off, no town names")
        map_key(a, guard, deadline, "W")
        wait_map(a, guard, deadline, A9, shows(state(), SQUAD_BOXES, lambda count: count == labels),
                 "W again: the town names back")
        evidence["towns_key"] = True

        # 5. What the team knows of the country: Mines, Items and airspace,
        # the sector information box and the landing zone.
        country = defaults[0]["country"]
        if not (country["known"] and not country["just_started"] and country["landing"] == A9 and
                country["sector"]["visited"] and country["drawn"]["shaded"] > 0 and country["drawn"]["landing"] == [0, 0]):
            raise SmokeFailure(f"the country is not on the map: {country}")
        map_key(a, guard, deadline, "M")
        mines = wait_map(a, guard, deadline, A9,
                         lambda value: shows(state(towns=False, mines=True), SQUAD_BOXES)(value) and
                         value["country"]["drawn"]["mine_texts"] > 0, "M: the mines' names, and Towns off")
        click(a, guard, deadline, *middle(defaults[0]["panel"]["items_rect"]), "LEFT")
        items = wait_map(a, guard, deadline, A9, shows(state(towns=False, teams=False, items=True), 0),
                         "the Items button: every other filter off")
        for colour, what in ((1, "airspace"), (2, "the coloured SAM sites"), (0, "the normal map again")):
            map_key(a, guard, deadline, "A")
            wait_map(a, guard, deadline, A9,
                     lambda value: value["filters"]["airspace"] == colour and
                     shows(state(towns=False, teams=False, airspace=colour), 0)(value), f"A: {what}")
        click(a, guard, deadline, *middle(defaults[0]["panel"]["weather_rect"]), "LEFT")
        wait_map(a, guard, deadline, A9,
                 lambda value: shows(state(towns=False, teams=False, weather=True), 0)(value) and
                 militia_note(value, WEATHER_LINE), "the weather button: its map and stock's words about it", within=6)
        map_key(a, guard, deadline, "Q")
        intel = wait_map(a, guard, deadline, A9,
                         lambda value: shows(state(towns=False, teams=False, intel=True), 0)(value) and
                         militia_note(value, INTEL_LINE) and value["country"]["drawn"]["intel_symbols"] > 0,
                         "Q: the intel map with the letter for the rebels, and stock's words", within=6)
        evidence["intel"] = intel["country"]["drawn"]
        map_key(a, guard, deadline, "ESC")
        wait_map(a, guard, deadline, A9, lambda value: militia_note(value, None), "Esc ending the words", within=3)
        map_key(a, guard, deadline, "R")
        wait_map(a, guard, deadline, A9,
                 lambda value: shows(state(towns=False, teams=False, weather=True), 0)(value) and militia_note(value, None),
                 "R: the weather again, without words")
        map_key(a, guard, deadline, "R")
        wait_map(a, guard, deadline, A9, shows(state(towns=False, teams=False), 0), "R again: the normal map")
        click(a, guard, deadline, *centre(a, guard, deadline, A10), "RIGHT")
        box = wait_map(a, guard, deadline, A10,
                       lambda value: value["country"]["box"]["shown"] and value["country"]["box"]["sector"] == A10 and
                       INTEL_LABEL in [line["label"] for line in value["country"]["box"]["lines"]],
                       "the information box of A10 with what the team learned")["country"]["box"]
        click(a, guard, deadline, *middle(box["exit"]), "LEFT")
        wait_map(a, guard, deadline, A9, lambda value: not value["country"]["box"]["shown"], "Exit closing that box")
        map_key(a, guard, deadline, "W")
        map_key(a, guard, deadline, "T")
        wait_map(a, guard, deadline, A9, shows(state(), SQUAD_BOXES), "W and T: stock's defaults again")
        a9 = centre(a, guard, deadline, A9)
        click(a, guard, deadline, *a9, "RIGHT")
        box = wait_map(a, guard, deadline, A9,
                       lambda value: value["country"]["box"]["shown"] and value["country"]["box"]["sector"] == A9 and
                       len(value["country"]["box"]["lines"]) > 3, "the sector information box of A9")["country"]["box"]
        click(a, guard, deadline, *middle(box["exit"]), "LEFT")
        wait_map(a, guard, deadline, A9, lambda value: not value["country"]["box"]["shown"], "Exit closing the box")
        landing = next((sector for sector in LANDING_TO
                        if not wait_map(a, guard, deadline, sector, lambda value: value["country"]["known"],
                                        "the country")["country"]["sector"]["air_theirs"]), None)
        if landing is None:
            raise SmokeFailure(f"the enemy holds the sky over all of {LANDING_TO}")
        map_key(a, guard, deadline, "A")
        wait_map(a, guard, deadline, A9,
                 lambda value: value["filters"]["airspace"] == 1 and value["country"]["drawn"]["landing"] == A9,
                 "A: airspace with the bullseye")
        for start, end in ((A9, landing), (landing, A9)):
            click(a, guard, deadline, *centre(a, guard, deadline, start), "LEFT")
            wait_map(a, guard, deadline, A9, lambda value: militia_note(value, LANDING_CHOOSE),
                     f"stock's question after a click on the bullseye in {start}", within=3)
            click(a, guard, deadline, *centre(a, guard, deadline, end), "LEFT")
            for probe, name in ((a, "client A"), (b, "client B")):
                wait_map(probe, guard, deadline, A9, landing_at(end, LANDING_MOVED, probe is a),
                         f"the landing zone in {end} with stock's line on {name}", within=4)
            # A click while the line is up would only end it.
            map_key(a, guard, deadline, "ESC")
            wait_map(a, guard, deadline, A9, lambda value: militia_note(value, None), "Esc ending the line", within=3)
        for _ in range(2):
            map_key(a, guard, deadline, "A")
        map_key(a, guard, deadline, "W")
        # Client B's last line goes by itself.
        for probe, name in ((a, "client A"), (b, "client B")):
            wait_map(probe, guard, deadline, A9,
                     lambda value: shows(state(), SQUAD_BOXES)(value) and militia_note(value, None),
                     f"stock's defaults and no note on {name}")
        evidence["country"] = {"visited": country["visited"], "towns": country["towns"], "mines": country["mines"],
                               "sams": country["sams"], "shaded": country["drawn"]["shaded"],
                               "mine_texts": mines["country"]["drawn"]["mine_texts"],
                               "items_drawn": items["country"]["drawn"]["items"], "box": box, "landing_moved_to": landing}

        # 6. With Teams off, the move box of A9 starts the squad's route and turns
        # Teams on (stock's map click); a right click cancels the plot.
        map_key(a, guard, deadline, "T")
        wait_map(a, guard, deadline, A9, shows(state(teams=False), 0), "T: Teams off")
        squad = centre(a, guard, deadline, A9)
        start_plot(a, A9, None, deadline, guard)
        plotting = wait_map(a, guard, deadline, A9,
                            lambda value: value["plotting"] and value["from"] == A9 and
                            shows(state(), SQUAD_BOXES)(value),
                            "A9's move box plots the squad's route and turns Teams on")
        evidence["plot_turned_teams_on"] = {"group": plotting["group"], "boxes": plotting["drawn_boxes"]}
        click(a, guard, deadline, *squad, "RIGHT")
        wait_map(a, guard, deadline, A9, plot_ended_unchanged, "the plot cancelled")

        # 7. (M1b) Militia in a campaign without militia. No pauses: the note
        # lasts 5,350 ms. Client A's press on the Militia button: Militia on,
        # Teams off, no militia box, stock's no-militia note.
        militia = defaults[0]["panel"]["militia_rect"]
        point = [militia[0] - 1, militia[1] + militia[3] // 2] if args.miss_militia else middle(militia)
        evidence["militia_press"] = point
        click(a, guard, deadline, *point, "LEFT")
        try:
            noted = wait_map(a, guard, deadline, A9,
                             lambda value: shows(state(teams=False, militia=True), 0)(value) and no_militia(value) and
                             militia_note(value, NO_MILITIA_LINE),
                             "Militia on with no militia box and stock's no-militia note", within=3)
        except SmokeFailure as error:
            raise SmokeFailure(f"the Militia button did not turn the filter on: {error}") from error
        evidence["militia_on"] = {"revision": noted["militia"]["revision"], "note": noted["militia"]["note"],
                                  "drawn": noted["militia"]["drawn"], "totals": noted["militia"]["totals"]}
        # Esc ends the note and does nothing else: Militia stays on.
        map_key(a, guard, deadline, "ESC")
        wait_map(a, guard, deadline, A9,
                 lambda value: shows(state(teams=False, militia=True), 0)(value) and militia_note(value, None) and
                 value["militia"]["note"]["ended"] == "input",
                 "Esc ending the note, Militia still on", within=3)
        evidence["note_esc"] = "input"
        # Client B's filters are its own: Teams on, Militia off, no note.
        seen_b = wait_map(b, guard, deadline, A9,
                          lambda value: shows(state(), SQUAD_BOXES)(value) and militia_note(value, None) and
                          no_militia(value), "client B's map unchanged, with the map record and no note")
        evidence["client_b_militia"] = {"revision": seen_b["militia"]["revision"], "drawn": seen_b["militia"]["drawn"]}
        # Z: Militia off, no note. Z again: on, the note again, gone after its time.
        map_key(a, guard, deadline, "Z")
        wait_map(a, guard, deadline, A9, lambda value: shows(state(teams=False), 0)(value) and militia_note(value, None),
                 "Z: Militia off, no note", within=3)
        map_key(a, guard, deadline, "Z")
        pressed = time.monotonic()
        wait_map(a, guard, deadline, A9,
                 lambda value: shows(state(teams=False, militia=True), 0)(value) and
                 militia_note(value, NO_MILITIA_LINE), "Z again: Militia on with the note", within=3)
        timed = wait_map(a, guard, deadline, A9,
                         lambda value: shows(state(teams=False, militia=True), 0)(value) and
                         militia_note(value, None) and value["militia"]["note"]["ended"] == "timeout",
                         "the note gone after stock's time, Militia still on", within=15)
        hidden_after = round(time.monotonic() - pressed, 2)
        evidence["note_timeout"] = {"after_s": hidden_after, "stock_s": NO_MILITIA_SECONDS,
                                    "ended": timed["militia"]["note"]["ended"]}
        if not NO_MILITIA_SECONDS - 0.3 <= hidden_after <= NO_MILITIA_SECONDS + 1.5:
            raise SmokeFailure(f"the note went after {hidden_after} s, not stock's {NO_MILITIA_SECONDS} s")
        # T: Teams on and Militia off (stock's TurnOnShowTeamsMode).
        map_key(a, guard, deadline, "T")
        wait_map(a, guard, deadline, A9, shows(state(), SQUAD_BOXES), "T: Teams on, Militia off")

        # 8. (M1b) Militia on ends a route plot and says only that, plotting
        # or confirming; the would-be confirming click sends nothing.
        before = query(a, "CAMPAIGN_UI", "campaign_ui", deadline, guard)
        earlier = (before["action_result"] or {}).get("request_id", 0)
        target = centre(a, guard, deadline, PLOT_TO)
        aborted = {}
        for confirming in (False, True):
            start_plot(a, A9, None, deadline, guard)
            if confirming:
                click(a, guard, deadline, *target, "LEFT")
                wait_map(a, guard, deadline, A9, lambda value: value["confirming"] and value["destination"] == PLOT_TO,
                         "the route waiting for its confirming click")
            map_key(a, guard, deadline, "Z")
            ended = wait_map(a, guard, deadline, A9,
                             lambda value: plot_ended_unchanged(value) and not value["confirming"] and
                             not value["drawn_route"] and not value["prompt"]["shown"] and
                             shows(state(teams=False, militia=True), 0)(value),
                             f"Militia on ending the plot{' while confirming' if confirming else ''}, the destination "
                             f"unchanged", within=3)
            if confirming:
                click(a, guard, deadline, *target, "LEFT")
                time.sleep(1.5)
                wait_map(a, guard, deadline, A9, lambda value: not value["plotting"] and militia_note(value, None),
                         "the would-be confirming click starting nothing")
            aborted["confirming" if confirming else "plotting"] = {"plotting": ended["plotting"],
                                                                   "note": ended["militia"]["note"]["text"]}
            map_key(a, guard, deadline, "T")
            wait_map(a, guard, deadline, A9, shows(state(), SQUAD_BOXES), "T: Teams on, Militia off")
        after = query(a, "CAMPAIGN_UI", "campaign_ui", deadline, guard)
        if after["action_pending"] or (after["action_result"] or {}).get("request_id", 0) != earlier:
            raise SmokeFailure(f"a travel order was sent after Militia ended the plot: {after['action_result']}")
        evidence["plot_ended_by_militia"] = aborted

        # 9. (M1b) Every end of a plot takes the note's place (AbortMovementPlottingMode).
        # With the note up, the team list's destination starts the squad's plot
        # and leaves the note (TeamListDestinationRegionBtnCallBack; Teams on,
        # Militia off). The note lasts 5,350 ms: each round takes well under it.
        listed = wait_map(a, guard, deadline, A9, lambda value: value["team"]["shown"] and value["team"]["count"] > 0,
                          "the team list beside the map")
        destination = middle(cell(listed["team"], DESTINATION_CELL, 0))
        assignment = middle(cell(listed["team"], ASSIGNMENT_CELL, 0))
        off_map = middle(listed["team"]["status_box"])
        tactical = middle(listed["panel"]["tactical_rect"])
        endings = {}

        def note_up(what):
            map_key(a, guard, deadline, "Z")
            wait_map(a, guard, deadline, A9,
                     lambda value: shows(state(teams=False, militia=True), 0)(value) and
                     militia_note(value, NO_MILITIA_LINE), f"Z: Militia on with the note, {what}", within=3)

        def plot_from_list(what):
            click(a, guard, deadline, *destination, "LEFT")
            wait_map(a, guard, deadline, A9,
                     lambda value: value["plotting"] and value["from"] == A9 and shows(state(), SQUAD_BOXES)(value) and
                     militia_note(value, NO_MILITIA_LINE),
                     f"the list's destination starting the squad's plot with the note still up, {what}", within=3)

        # Space while plotting only ends the plot (CommonTimeCompressionChecks).
        note_up("before Space")
        plot_from_list("before Space")
        map_key(a, guard, deadline, "SPACE")
        endings["space"] = wait_map(a, guard, deadline, A9, plot_ended_unchanged,
                                    "Space ending the plot and the note", within=3)["militia"]["note"]["text"]
        # A right click off the map ends the plot, and with it the note.
        note_up("before the right click")
        plot_from_list("before the right click")
        click(a, guard, deadline, *off_map, "RIGHT")
        endings["right_click"] = wait_map(a, guard, deadline, A9, plot_ended_unchanged,
                                          "a right click off the map ending the plot and the note",
                                          within=3)["militia"]["note"]["text"]
        # Stock's Esc chain takes the message before the assignment menu.
        note_up("before the assignment menu")
        click(a, guard, deadline, *assignment, "LEFT")
        wait_map(a, guard, deadline, A9,
                 lambda value: value["assign"]["first"] != NO_BOX and militia_note(value, NO_MILITIA_LINE),
                 "stock's assignment menu open with the note still up", within=3)
        map_key(a, guard, deadline, "ESC")
        endings["esc_before_menu"] = wait_map(
            a, guard, deadline, A9,
            lambda value: value["assign"]["first"] != NO_BOX and militia_note(value, None) and
            value["militia"]["note"]["ended"] == "input",
            "Esc ending the note first, the assignment menu still open", within=3)["militia"]["note"]["ended"]
        map_key(a, guard, deadline, "ESC")
        wait_map(a, guard, deadline, A9, lambda value: value["assign"]["first"] == NO_BOX and militia_note(value, None),
                 "the second Esc closing the assignment menu", within=3)
        # Stock's exit buttons leave the message to EndMapScreen: the note goes with the map.
        map_key(a, guard, deadline, "T")
        wait_map(a, guard, deadline, A9, shows(state(), SQUAD_BOXES), "T: Teams on, Militia off")
        note_up("before the Tactical button")
        click(a, guard, deadline, *tactical, "LEFT")
        endings["tactical"] = wait_map(a, guard, deadline, A9, note_left_to_the_map,
                                       "the Tactical button leaving the note to the map's going",
                                       within=60)["militia"]["note"]["ended"]
        evidence["plot_ends_end_the_note"] = endings

        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: both clients showed stock's filter buttons at their defaults (Towns and Teams on, none "
              f"hatched, {SQUAD_BOXES} boxes, {labels} town names); client A's Teams button and T key hid the "
              f"squad boxes while client B's stayed; W hid and showed the town names; M, Items and A "
              f"showed the mines, the items and the airspace; a right click opened A9's information box; the landing "
              f"zone went to {landing} and back, with stock's line for both players; "
              f"A9's move box with Teams off plotted and turned Teams on; the Militia "
              f"button put up stock's no-militia note (Esc ended it, client B showed none), Z brought it back "
              f"and it went after {hidden_after} s (stock: {NO_MILITIA_SECONDS} s); Militia on ended a plot, "
              f"plotting and confirming, with stock's 'Destination unchanged.' and no travel order; Space and a "
              f"right click off the map each ended a plot with the same words, Esc ended the note before the "
              f"assignment menu, and the Tactical button left the note to the map's going ({endings['tactical']}).", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed map filters failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "map-filters-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
