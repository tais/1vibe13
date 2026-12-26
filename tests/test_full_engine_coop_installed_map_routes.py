"""Route planning probe: a client played by a small model, waypoints and changes on the way."""
import time
import unittest
from unittest.mock import patch

import full_engine_coop_installed_map_routes as probe

SQUAD, MERC = [3, 4], [1, 7]
CENTRES = {(9, 1): [700, 90], (10, 2): [730, 120], (13, 4): [820, 180]}
WAYS = {((9, 1), (10, 2)): [[10, 1, 80], [10, 2, 90]],
        ((9, 1), (13, 4)): [[10, 1, 80], [11, 1, 80], [12, 1, 80], [13, 1, 80], [13, 2, 80], [13, 3, 80], [13, 4, 80]],
        ((10, 2), (13, 4)): [[11, 2, 80], [12, 2, 80], [13, 2, 80], [13, 3, 80], [13, 4, 80]]}
CELLS = [[[10, 100, 40, 10]] * 7, [[10, 110, 40, 10]] * 7]


class Map:
    """What the client's plot does with the clicks, and the server's way for the squad."""

    def __init__(self):
        self.way, self.plot, self.stop, self.sent, self.replies = [[9, 1, 0]], None, None, 0, {}

    def sector_at(self, point):
        return next((list(sector) for sector, centre in CENTRES.items() if centre == point), None)

    def clicked(self, point, button):
        sector = self.sector_at(point)
        if sector is None:  # the merc's destination in the list
            self.plot, self.stop = (None, None) if button == "RIGHT" else (list(self.way), None)
            if button == "RIGHT":
                self.way = self.way[:1]
        elif self.plot is None:
            raise AssertionError("a click on the map without a plot")
        elif button == "RIGHT":
            self.plot = self.plot[:[step[:2] for step in self.plot].index(sector) + 1]
            self.stop = sector
        elif sector == self.stop:
            self.way, self.plot, self.stop = self.plot, None, None
        else:
            self.plot = self.plot + WAYS[(tuple(self.plot[-1][:2]), tuple(sector))]
            self.stop = sector

    def send(self, verb, *args):
        self.sent += 1
        if verb == "CLICK":
            self.clicked(list(args[:2]), args[2])
            self.replies[self.sent] = {"kind": "click", "queued": True}
        else:
            self.replies[self.sent] = {
                "kind": "map", "shown": True, "centre": CENTRES[tuple(args)], "plotting": self.plot is not None,
                "confirming": self.stop is not None, "group": SQUAD, "way": self.plot or [], "militia": {"note": {"shown": False}},
                "team": {"shown": True, "order": [[9, 9], MERC], "cells": CELLS},
                "route_box": {"waiting": False, "squads": [{"group": SQUAD, "way": self.way, "may_order": True}]}}
        return self.sent

    def receive(self, request, kinds, deadline, guard):
        return self.replies.pop(request)


class MapRoutesProbeTests(unittest.TestCase):
    def test_a_way_goes_from_sector_to_sector(self):
        way = [[9, 1, 0], [10, 1, 80], [10, 2, 90]]
        self.assertTrue(probe.goes(way, [9, 1], [10, 2]))
        self.assertTrue(probe.goes(way, [9, 1], [10, 2], [10, 1]))
        self.assertFalse(probe.goes(way, [9, 1], [10, 2], [9, 2]), "not by way of B9")
        self.assertFalse(probe.goes(way, [9, 1], [13, 4]))
        self.assertFalse(probe.goes(None, [9, 1], [10, 2]))
        self.assertFalse(probe.goes([way[0], way[2]], [9, 1], [10, 2]), "no step over a corner")
        self.assertFalse(probe.goes([way[0], [10, 1, 0], way[2]], [9, 1], [10, 2]), "every step takes time")

    def play(self, stops):
        model = Map()
        routes = probe.Routes([model, model], None, time.monotonic() + 2)
        with patch.object(probe, "start_plot", side_effect=lambda *args: setattr(model, "plot", [[9, 1, 0]])):
            plotted = routes.by_way_of(model, SQUAD, stops)
        return model, routes, plotted

    def test_waypoints_a_shorter_route_and_none(self):
        model, routes, plotted = self.play([probe.B10, probe.D13])
        self.assertEqual(probe.sectors(plotted)[2], probe.B10)
        shown = routes.both_show(SQUAD, lambda way: probe.goes(way, probe.A9, probe.D13, probe.B10), "the way")
        self.assertEqual(shown, [plotted, plotted])
        routes.shorten(model, SQUAD, MERC, probe.B10)
        self.assertEqual(probe.sectors(model.way), [[9, 1], [10, 1], [10, 2]])
        routes.take_away(model, MERC)
        self.assertEqual(model.way, [[9, 1, 0]])

    def test_without_the_waypoint_the_probe_fails(self):
        _, routes, plotted = self.play([probe.D13])
        self.assertFalse(probe.goes(plotted, probe.A9, probe.D13, probe.B10))


if __name__ == "__main__":
    unittest.main()
