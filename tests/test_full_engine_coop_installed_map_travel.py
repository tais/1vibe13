"""Strategic-map travel probe helpers."""
from pathlib import Path
import re
import unittest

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
        shown = {"plotting": True, "hovered": [13, 4], "route": route, "drawn_route": route}
        self.assertTrue(check(shown))
        self.assertFalse(check(dict(shown, drawn_route=[])), "the renderer must have drawn the route")
        self.assertFalse(check(dict(shown, drawn_route=route[:2])), "the whole route")
        self.assertFalse(check(dict(shown, plotting=False)))
        self.assertFalse(check(dict(shown, hovered=[10, 1])))
        self.assertFalse(check(dict(shown, route=[[9, 1]])))
        self.assertFalse(check(dict(shown, route=[[10, 1], [13, 4]], drawn_route=[[10, 1], [13, 4]])))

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
