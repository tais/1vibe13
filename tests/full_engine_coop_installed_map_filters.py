#!/usr/bin/env python3
"""Installed strategic-map filters probe (S6a): stock's six filter buttons.

After the starter victory at A9 both clients show the stock strategic map with
stock's six filter buttons (Towns, Mines, Teams, Militia, Airspace, Items) at
stock's places: on the map's frame, or in the bottom panel in the 1280x720
layout. The filters are each player's own view:
1. both clients start at stock's new-game defaults: Towns and Teams on (their
   "on" pictures), the rest off; Mines, Militia, Airspace and Items hatched
   (what they show is not replicated yet); four squad boxes at A9 and the
   town names drawn;
2. client A's left press on the Teams button turns Teams off: its off
   picture, no squad boxes; client B's map is unchanged;
3. a second press turns it on again, with the four boxes;
4. stock's W key turns Towns off (no town names) and on again;
5. stock's M key and a press on the hatched Items button change nothing;
6. with Teams off (stock's T key), a click on A9 starts the squad's route and
   turns Teams on, as stock's map click does; a right click cancels the plot.
Queued Screen input, not physical OS input or pixels. --miss-button is the
negative control: the press lands one pixel left of the Teams button and the
filter stays on.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import wait_shared
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_drassen_leg import A9, STRATEGIC, Leg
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
FILTERS = ("towns", "mines", "teams", "militia", "airspace", "items")
OFF_FRAMES, ON_FRAMES = (5, 4, 3, 8, 2, 1), (14, 13, 12, 17, 11, 10)
# Towns and Teams work; the others are hatched until their data is replicated.
HATCHED = [False, True, False, True, True, True]
SQUAD_BOXES = 4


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
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.client_resolution is not None and not 0 <= args.client_resolution <= 30:
        parser.error("the client resolution must be a Ja2/local.h id")
    return args


def frames(states):
    """The frames each filter's state should draw."""
    return [ON_FRAMES[index] if states[name] else OFF_FRAMES[index] for index, name in enumerate(FILTERS)]


def shows(states, boxes=None, labels=None):
    """A MAP predicate: the filters in `states` (airspace by its 0/1/2), the
    buttons drawn with their pictures and hatch, and the layers drawn."""
    def check(value):
        if not value["shown"] or value["panel"]["frames"] <= 0:
            return False
        filters = value["filters"]
        if any(bool(filters[name]) != bool(states[name]) for name in FILTERS):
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
    base = {"towns": True, "mines": False, "teams": True, "militia": False, "airspace": 0, "items": False}
    base.update(changes)
    return base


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
                "physical_input_verified": False, "paint_verified": False, "negative_control": args.miss_button,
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

        # 5. A hatched filter's key and button change nothing.
        map_key(a, guard, deadline, "M")
        click(a, guard, deadline, *middle(defaults[0]["panel"]["items_rect"]), "LEFT")
        time.sleep(1.0)
        wait_map(a, guard, deadline, A9, shows(state(), SQUAD_BOXES), "M and the hatched Items button: no change")
        evidence["hatched_inert"] = True

        # 6. With Teams off, a click on A9 starts the squad's route and turns
        # Teams on (stock's map click); a right click cancels the plot.
        map_key(a, guard, deadline, "T")
        wait_map(a, guard, deadline, A9, shows(state(teams=False), 0), "T: Teams off")
        squad = centre(a, guard, deadline, A9)
        click(a, guard, deadline, *squad, "LEFT")
        plotting = wait_map(a, guard, deadline, A9,
                            lambda value: value["plotting"] and value["from"] == A9 and
                            shows(state(), SQUAD_BOXES)(value),
                            "a click on A9 plots the squad's route and turns Teams on")
        evidence["plot_turned_teams_on"] = {"group": plotting["group"], "boxes": plotting["drawn_boxes"]}
        click(a, guard, deadline, *squad, "RIGHT")
        wait_map(a, guard, deadline, A9, lambda value: not value["plotting"], "the plot cancelled")

        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: both clients showed stock's filter buttons at their defaults (Towns and Teams on, four "
              f"hatched, {SQUAD_BOXES} boxes, {labels} town names); client A's Teams button and T key hid the "
              f"squad boxes while client B's stayed; W hid and showed the town names; M and the hatched Items "
              f"button changed nothing; a click on A9 with Teams off plotted and turned Teams on.", flush=True)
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
