#!/usr/bin/env python3
"""Installed route planning probe: stock's waypoints on the co-op client, and changes on the way.

After the starter victory at A9 the player who may send the squad does, with the mouse:
1. the move box starts the plot; a click on B10 and one on D13 make a route by way of B10, and a second
   click on D13 sends it. Both clients show the squad's whole way: over B10, to D13;
2. a click on a merc's destination in the team list plots on from that route; a right click on B10 cuts the
   rest off, and a click there sends the shorter route;
3. a right click on the merc's destination takes the route away. No time has passed, so the squad stands in A9
   again.
The clock never runs. Queued Screen input, not physical OS input or pixels. --no-waypoint is the negative
control: without the click on B10 the way goes where stock's planner likes, and the probe fails.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import (
    group_with_id, map_click, map_view, may_order, start_plot, wait_shared,
)
from full_engine_coop_installed_drassen_leg import A9, D13, STRATEGIC, Leg
from full_engine_coop_installed_map_team import DESTINATION_CELL, cell, middle, squad_of
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
B10 = [10, 2]


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--no-waypoint", action="store_true", help="negative control: plot straight to D13")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def way_of(value, group):
    """The way the server says squad `group` has: [x, y, minutes from the sector before], its own sector first."""
    for squad in value["route_box"]["squads"]:
        if squad["group"] == list(group):
            return squad["way"]
    return None


def sectors(way):
    return [step[:2] for step in way]


def goes(way, start, end, by=None):
    """The way leads from `start` to `end`, one sector to the next, every step takes time, and `by` is on it."""
    if not way or way[0][:2] != start or way[-1][:2] != end or way[0][2]:
        return False
    for before, after in zip(way, way[1:]):
        if abs(before[0] - after[0]) + abs(before[1] - after[1]) != 1 or after[2] <= 0:
            return False
    return by is None or by in sectors(way)


class Routes:
    def __init__(self, probes, guard, deadline):
        self.probes, self.guard, self.deadline = probes, guard, deadline

    def centre(self, probe, sector):
        return map_view(probe, self.guard, self.deadline, sector,
                        lambda value: value["shown"] and value["centre"][0] >= 0, f"sector {sector} on the screen")["centre"]

    def both_show(self, group, predicate, what):
        """Both players' maps have the squad's way."""
        return [way_of(map_view(probe, self.guard, self.deadline, A9, lambda value: predicate(way_of(value, group)),
                                f"{what} on {name}'s map"), group)
                for probe, name in zip(self.probes, ("client-a", "client-b"))]

    def group_is(self, group, predicate, what, within=20):
        until = min(self.deadline, time.monotonic() + within)
        while time.monotonic() < until:
            seen = group_with_id(wait_shared(self.probes, self.guard, within, lambda value: True), group)
            if predicate(seen):
                return seen
            time.sleep(0.2)
        raise SmokeFailure(f"the server never had {what}: {seen}")

    def by_way_of(self, probe, group, stops):
        """The move box, a click on every stop and one more on the last."""
        points = [self.centre(probe, stop) for stop in stops]
        start_plot(probe, A9, group, self.deadline, self.guard)
        shown = None
        for stop, point in zip(stops, points):
            map_click(probe, point, self.deadline, self.guard)
            shown = map_view(probe, self.guard, self.deadline, stop, lambda value: value["confirming"] and
                             goes(value["way"], A9, stop), f"the way as far as {stop}")
        map_click(probe, points[-1], self.deadline, self.guard)
        self.plot_over(probe)
        return shown["way"]

    def plot_over(self, probe):
        map_view(probe, self.guard, self.deadline, A9, lambda value: not value["plotting"] and
                 not value["route_box"]["waiting"], "the plot over and its order answered")

    def destination_cell(self, probe, actor):
        """Where the team list shows where `actor` goes."""
        team = map_view(probe, self.guard, self.deadline, A9, lambda value: value["team"]["shown"] and
                        actor in value["team"]["order"], f"merc {actor} in the list")["team"]
        return middle(cell(team, DESTINATION_CELL, team["order"].index(actor)))

    def shorten(self, probe, group, actor, sector):
        """A click on the destination, a right click on `sector`, and a click there."""
        point = self.centre(probe, sector)
        # A click on the map would only end stock's note about the last route.
        map_view(probe, self.guard, self.deadline, sector, lambda value: not value["militia"]["note"]["shown"], "stock's note gone")
        map_click(probe, self.destination_cell(probe, actor), self.deadline, self.guard)
        map_view(probe, self.guard, self.deadline, sector, lambda value: value["plotting"] and value["group"] == group and
                 goes(value["way"], A9, D13), "the squad's route plotted on")
        map_click(probe, point, self.deadline, self.guard, "RIGHT")
        map_view(probe, self.guard, self.deadline, sector, lambda value: value["plotting"] and
                 goes(value["way"], A9, sector), f"the rest behind {sector} cut off")
        map_click(probe, point, self.deadline, self.guard)
        self.plot_over(probe)

    def take_away(self, probe, actor):
        map_click(probe, self.destination_cell(probe, actor), self.deadline, self.guard, "RIGHT")
        self.plot_over(probe)


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("map routes probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-map-routes-"))
    print(f"Installed map routes logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "stock_strategic_map_waypoints_and_changes", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "negative_control": args.no_waypoint,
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
        groups = wait_shared(leg.probes, leg.guard, timeout,
                             lambda value: value["campaign"][0]["phase"] == STRATEGIC)["groups"][0]
        standing = [group for group in groups["groups"]
                    if [group["x"], group["y"]] == A9 and not group["between"] and group["members"]]
        if not standing:
            raise SmokeFailure(f"no squad stands at A9 after the starter victory: {groups}")
        first = standing[0]["members"][0]
        actor = [first["slot"], first["inc"]]
        squad, _ = squad_of(groups, actor)
        routes = Routes(leg.probes, leg.guard, time.monotonic() + timeout)
        player = leg.probes[may_order(leg.probes, squad, 0, routes.deadline, leg.guard)]

        # 1. By way of B10 to D13.
        evidence["plotted"] = routes.by_way_of(player, squad, [D13] if args.no_waypoint else [B10, D13])
        evidence["way"] = routes.both_show(squad, lambda way: goes(way, A9, D13, B10), "the way over B10 to D13")
        for way in evidence["way"]:
            if sectors(way) != sectors(evidence["plotted"]):
                raise SmokeFailure(f"the squad took {way}, not the route the map showed: {evidence['plotted']}")
        routes.group_is(squad, lambda group: group["between"] and [group["destination_x"], group["destination_y"]] == D13,
                        "the squad on its way to D13")

        # 2. Only as far as B10.
        routes.shorten(player, squad, actor, B10)
        evidence["shortened"] = routes.both_show(squad, lambda way: goes(way, A9, B10), "the way that ends in B10")

        # 3. Not at all.
        routes.take_away(player, actor)
        evidence["ended"] = routes.both_show(squad, lambda way: way is not None and len(way) == 1, "no way any more")
        routes.group_is(squad, lambda group: not group["between"] and not group["destination_x"] and
                        [group["x"], group["y"]] == A9, "the squad in A9 again")

        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        print(f"PASS: the squad left by way of B10 ({evidence['plotted']}), both maps showed the whole way, a right click "
              f"on B10 cut the rest off and one on the merc's destination took the route away.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed map routes failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "map-routes-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
