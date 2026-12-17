"""Strategic-map message list probe helpers."""
from pathlib import Path
import re
import unittest

import full_engine_coop_installed_map_messages as probe

ROOT = Path(__file__).resolve().parents[1]
ENTRY = ROOT / "tests/full_engine_coop_installed_entry.cpp"


def constant(path, name):
    text = (ROOT / path).read_text(encoding="utf-8")
    return int(re.search(rf"\b{name}\s*=\s*(\d+)", text).group(1))


class MapMessagesProbeTests(unittest.TestCase):
    def test_the_arrow_frames_are_the_renderers(self):
        panel = "Ja2/FullEngineCoopClientMapPanel.cpp"
        self.assertEqual(constant(panel, "UpGrayed"), probe.UP_GRAYED)
        self.assertEqual(constant(panel, "UpNormal"), probe.UP_NORMAL)
        self.assertEqual(constant(panel, "DownGrayed"), probe.DOWN_GRAYED)
        self.assertEqual(constant(panel, "DownNormal"), probe.DOWN_NORMAL)

    def test_the_arrows_follow_stocks_enable_rules(self):
        self.assertEqual(probe.arrow_frames(0, 5, 9), (probe.UP_GRAYED, probe.DOWN_GRAYED))
        self.assertEqual(probe.arrow_frames(5, 14, 9), (probe.UP_NORMAL, probe.DOWN_GRAYED))
        self.assertEqual(probe.arrow_frames(2, 14, 9), (probe.UP_NORMAL, probe.DOWN_NORMAL))
        self.assertEqual(probe.arrow_frames(0, 14, 9), (probe.UP_GRAYED, probe.DOWN_NORMAL))

    def test_the_slider_and_the_bar_use_stocks_formulas(self):
        bar = [678, 59, 11]  # MESSAGE_SCROLL_AREA_HEIGHT and SLIDER_HEIGHT under a 768-row screen
        self.assertEqual(probe.slider_y(bar, 5, 14, 9), 678 + 48)
        self.assertEqual(probe.slider_y(bar, 4, 14, 9), 678 + 38)
        self.assertEqual(probe.slider_y(bar, 0, 5, 9), -1)
        # The same cases as the list model's unit test.
        self.assertEqual(probe.bar_index(2, bar, 14, 9), 0)
        self.assertEqual(probe.bar_index(58, bar, 14, 9), 5)
        self.assertEqual(probe.bar_index(29, bar, 14, 9), 3)

    def test_rows_fit_the_width_the_list_shows(self):
        value = {"text_width": 674, "panel_rect": [171, 647, 1024, 121], "messages": ["a", "b"], "row_widths": [674, 12]}
        self.assertTrue(probe.fits(value))
        self.assertFalse(probe.fits(dict(value, row_widths=[675, 12])))
        self.assertFalse(probe.fits(dict(value, text_width=694, row_widths=[690, 12])))
        self.assertTrue(probe.fits(dict(value, text_width=685, row_widths=[685, 12])))
        self.assertFalse(probe.fits(dict(value, row_widths=[12])))

    def test_the_long_line_is_found_between_its_rows_and_line_one(self):
        rows = ["Co-op test long line: the map's", "message list wraps", probe.short_line(1), probe.short_line(2)]
        self.assertEqual(probe.long_line_rows(rows), rows[:2])
        self.assertIsNone(probe.long_line_rows(rows[1:]))
        self.assertIsNone(probe.long_line_rows(rows[:2]))

    def test_the_seeded_lines_are_the_fixtures(self):
        source = ENTRY.read_text(encoding="utf-8")
        start = source.index('L"Co-op test long line:')
        pieces = re.findall(r'L"((?:[^"\\]|\\.)*)"', source[start:source.index(");", start)])
        self.assertEqual("".join(pieces), probe.LONG_TEXT)
        self.assertLessEqual(len(probe.LONG_TEXT), constant("Multiplayer/CoopMessageLog.h", "CoopMessageLogLineUnits"))
        self.assertIn('L"Co-op test line %d of %d", sent, lines', source)
        self.assertIn('"[co-op entry test] messages seeded: %d\\n"', source)
        self.assertIn(f'std::filesystem::path trigger("{probe.TRIGGER}")', source)
        self.assertIn(f'std::fopen("{probe.TRIGGER}", "r")', source)
        self.assertEqual(probe.SEEDED.format(12), "[co-op entry test] messages seeded: 12")

    def test_the_negative_control_only_moves_the_first_click(self):
        self.assertTrue(probe.parse_arguments(["--miss-arrow"]).miss_arrow)
        self.assertFalse(probe.parse_arguments([]).miss_arrow)
        source = Path(probe.__file__).read_text(encoding="utf-8")
        self.assertIn('target = [ends[0]["up_rect"][0] - 3, up[1]] if args.miss_arrow else up', source)
        self.assertEqual(source.count("*target"), 1)


if __name__ == "__main__":
    unittest.main()
