"""Strategic-map travel probe helpers."""
from pathlib import Path
import re
import tempfile
import unittest
from unittest import mock

import full_engine_coop_installed_map_travel as probe

ROOT = Path(__file__).resolve().parents[1]


def cursor_names():
    text = (ROOT / "Ja2" / "FullEngineCoopClientCursorPolicy.h").read_text(encoding="utf-8")
    body = re.search(r"enum class FullEngineCoopClientCursor : std::uint8_t\s*\{(.*?)\};", text, re.S).group(1)
    body = re.sub(r"//[^\n]*", "", body)
    return [name.strip() for name in body.split(",") if name.strip()]


class MapTravelProbeTests(unittest.TestCase):
    def test_the_cursor_ids_are_the_screens(self):
        names = cursor_names()
        self.assertEqual((names.index("MapFoot"), names.index("MapConfirm")), (probe.MAP_FOOT, probe.MAP_CONFIRM))

    def test_the_route_check_needs_the_whole_route_under_the_mouse(self):
        check = probe.route_to([13, 4], [9, 1])
        route = [[9, 1], [10, 1], [13, 4]]
        shown = {"plotting": True, "hovered": [13, 4], "route": route, "drawn_route": route,
                 "drawn_source": "estimate", "eta": {"route": []}}
        self.assertTrue(check(shown))
        self.assertFalse(check(dict(shown, drawn_route=[])), "the renderer must have drawn the route")
        self.assertFalse(check(dict(shown, drawn_route=route[:2])), "the whole route")
        self.assertFalse(check(dict(shown, plotting=False)))
        self.assertFalse(check(dict(shown, hovered=[10, 1])))
        self.assertFalse(check(dict(shown, route=[[9, 1]])))
        self.assertFalse(check(dict(shown, route=[[10, 1], [13, 4]], drawn_route=[[10, 1], [13, 4]])))

    def test_once_the_server_answers_the_drawn_route_is_the_servers(self):
        check = probe.route_to([13, 4], [9, 1])
        estimate = [[9, 1], [10, 1], [13, 4]]
        server = [[9, 1], [9, 2], [13, 4]]
        shown = {"plotting": True, "hovered": [13, 4], "route": estimate, "drawn_route": server,
                 "drawn_source": "server", "eta": {"route": server}}
        self.assertTrue(check(shown))
        self.assertFalse(check(dict(shown, drawn_route=estimate)), "the server's route, not the estimate")
        self.assertFalse(check(dict(shown, drawn_source="estimate")), "an estimate must match the estimate")
        self.assertFalse(check(dict(shown, eta={"route": [[10, 1], [13, 4]]}, drawn_route=[[10, 1], [13, 4]])),
                         "it still starts at the squad")

    def eta_reply(self, **eta):
        route = [[9, 1], [10, 1], [10, 2]]
        value = {"plotting": True, "hovered": [10, 2], "route": route, "drawn_route": route, "drawn_source": "server",
                 "eta": {"shown": True, "answered": True, "outcome": probe.PLANNED, "end": [10, 2], "minutes": 180,
                         "model_minutes": 180, "route": route, "legs": [90, 90], "frame": 2,
                         "rect": [774, 575, 100, 19]}}
        value["eta"].update(eta)
        return value

    def test_the_eta_check_needs_the_servers_minutes_and_route(self):
        check = probe.eta_answered([10, 2], [9, 1])
        self.assertTrue(check(self.eta_reply()))
        for field, value, why in (("shown", False, "the box must be drawn"),
                                  ("answered", False, "with an answer"),
                                  ("outcome", 2, "a planned one"),
                                  ("end", [13, 4], "for this route"),
                                  ("minutes", 0, "reading minutes"),
                                  ("model_minutes", 170, "the answer's"),
                                  ("legs", [90, 80], "the legs' sum"),
                                  ("legs", [180], "one leg per edge")):
            self.assertFalse(check(self.eta_reply(**{field: value})), why)
        self.assertFalse(check(dict(self.eta_reply(), drawn_source="estimate")), "and the server's route drawn")

    def test_a_clicked_sectors_way_reads_as_the_servers_answer(self):
        clicked = self.eta_reply(answered=False, outcome=0, end=[0, 0], route=[], legs=[])
        clicked.update(confirming=True, destination=[10, 2], way=[[9, 1, 0], [10, 1, 90], [10, 2, 90]])
        self.assertTrue(probe.eta_answered([10, 2], [9, 1])(probe.with_way(clicked)))
        for changes in ({"confirming": False}, {"destination": [13, 4]}, {"way": [[9, 1, 0]]}):
            value = self.eta_reply(answered=False, route=[], legs=[])
            value.update(confirming=True, destination=[10, 2], way=[[9, 1, 0], [10, 1, 90], [10, 2, 90]])
            value.update(changes)
            self.assertFalse(probe.eta_answered([10, 2], [9, 1])(probe.with_way(value)), changes)

    def test_the_eta_box_sits_where_stock_blits_it(self):
        probe.require_eta_box(self.eta_reply(), 8)
        probe.require_eta_box(self.eta_reply(rect=[1, 2, 100, 19], frame=0), 3)
        with self.assertRaisesRegex(probe.SmokeFailure, "not \\[774, 575\\]"):
            probe.require_eta_box(self.eta_reply(rect=[775, 575, 100, 19]), 8)
        with self.assertRaisesRegex(probe.SmokeFailure, "frame 2"):
            probe.require_eta_box(self.eta_reply(frame=1), 8)
        with self.assertRaisesRegex(probe.SmokeFailure, "no frame"):
            probe.require_eta_box(self.eta_reply(rect=[774, 575, 0, 0]), 8)
        self.assertEqual(probe.ETA_BOX[0][1], 0)
        self.assertEqual(probe.ETA_BOX[4][1], 1, "1280x720 sorts below 1024x768: stock's 800x600 frame")

    def test_the_resolution_comes_from_the_clients_ini(self):
        with tempfile.TemporaryDirectory() as folder:
            ini = Path(folder) / "Ja2.ini"
            ini.write_text("[Ja2 Settings]\nSCREEN_RESOLUTION = 8\nEDITOR_SCREEN_RESOLUTION = 3\n", encoding="utf-8")
            self.assertEqual(probe.ini_resolution(ini), 8)
            probe.set_resolution(ini, 4)
            self.assertEqual(probe.ini_resolution(ini), 4)

    def restless(self, minutes):
        def scripted():
            for value in minutes:
                yield self.eta_reply(minutes=value, answered=False)
            while True:
                yield self.eta_reply(minutes=minutes[-1], answered=False)
        replies = scripted()
        moves = []
        with mock.patch.object(probe, "centre", side_effect=lambda p, g, d, sector: sector), \
                mock.patch.object(probe, "mouse_at", side_effect=lambda p, g, d, point: moves.append(point)), \
                mock.patch.object(probe, "map_state", side_effect=lambda *args: next(replies)), \
                mock.patch.object(probe.time, "sleep"):
            try:
                probe.wait_eta(None, None, probe.time.monotonic() + 30, [10, 2], [9, 1], rest=False,
                               restless_to=[11, 2], within=0.05)
            finally:
                self.moves = moves

    def test_the_negative_control_keeps_the_mouse_moving_and_the_box_at_0(self):
        with self.assertRaisesRegex(probe.SmokeFailure, "the ETA box still reads 0"):
            self.restless([0])
        self.assertGreater(len(self.moves), 1)
        self.assertEqual(self.moves[:2], [[11, 2], [10, 2]], "between the sector and its neighbour")
        with self.assertRaisesRegex(probe.SmokeFailure, "although the mouse never rested"):
            self.restless([0, 0, 180])
        self.assertTrue(probe.parse_arguments(["--no-hover-hold"]).no_hover_hold)
        self.assertFalse(probe.parse_arguments([]).no_hover_hold)
        source = Path(probe.__file__).read_text(encoding="utf-8")
        self.assertIn("rest=hover_hold", source, "the control changes only the detour's hover")
        self.assertIn("not args.no_hover_hold)", source)

    def test_the_prompt_sits_where_stock_puts_it(self):
        self.assertTrue(probe.prompt_placed({"shown": True, "x": 600, "y": 400}, 330, 4))
        self.assertFalse(probe.prompt_placed({"shown": True, "x": 600, "y": 250}, 330, 4), "rows A-G: below the middle")
        self.assertTrue(probe.prompt_placed({"shown": True, "x": 600, "y": 200}, 330, 12))
        self.assertFalse(probe.prompt_placed({"shown": True, "x": 600, "y": 400}, 330, 12), "rows H-P: above the middle")
        self.assertFalse(probe.prompt_placed({"shown": False, "x": 600, "y": 400}, 330, 4), "it must be shown")

    def test_the_negative_control_skips_only_the_confirming_click(self):
        self.assertTrue(probe.parse_arguments(["--no-confirm-click"]).no_confirm_click)
        self.assertFalse(probe.parse_arguments([]).no_confirm_click)
        source = Path(probe.__file__).read_text(encoding="utf-8")
        self.assertEqual(source.count('click(probe, guard, deadline, *goal, "LEFT")'), 2)
        self.assertIn('    if confirm:\n        click(probe, guard, deadline, *goal, "LEFT")', source)


if __name__ == "__main__":
    unittest.main()
