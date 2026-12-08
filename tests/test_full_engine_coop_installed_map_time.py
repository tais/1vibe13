"""Strategic-map time probe helpers."""
from pathlib import Path
import re
import unittest

import full_engine_coop_installed_map_time as probe

ROOT = Path(__file__).resolve().parents[1]


def constant(path, name):
    text = (ROOT / path).read_text(encoding="utf-8")
    return int(re.search(rf"\b{name}\s*=\s*(\d+)", text).group(1))


class MapTimeProbeTests(unittest.TestCase):
    def test_the_clock_text_is_stocks(self):
        self.assertEqual(probe.expected_clock(86400 + 7 * 3600), "Day 1, 07:00")
        self.assertEqual(probe.expected_clock(2 * 86400 + 13 * 3600 + 5 * 60 + 59), "Day 2, 13:05")

    def test_a_control_is_clicked_in_its_middle(self):
        self.assertEqual(probe.middle([100, 200, 15, 10]), [107, 205])
        with self.assertRaises(probe.SmokeFailure):
            probe.middle([100, 200, 0, 10])

    def test_the_arrow_frames_are_the_renderers(self):
        panel = "Ja2/FullEngineCoopClientMapPanel.cpp"
        self.assertEqual(constant(panel, "FasterGrayed"), probe.FASTER_GRAYED)
        self.assertEqual(constant(panel, "FasterNormal"), probe.FASTER_NORMAL)
        self.assertEqual(constant(panel, "SlowerGrayed"), probe.SLOWER_GRAYED)
        self.assertEqual(constant(panel, "SlowerNormal"), probe.SLOWER_NORMAL)

    def test_the_expected_frames_follow_stocks_enable_rules(self):
        self.assertEqual(probe.expected_frames(True, False), (probe.FASTER_NORMAL, probe.SLOWER_GRAYED))
        self.assertEqual(probe.expected_frames(True, True), (probe.FASTER_NORMAL, probe.SLOWER_NORMAL))
        self.assertEqual(probe.expected_frames(False, True), (probe.FASTER_GRAYED, probe.SLOWER_GRAYED))
        self.assertEqual(probe.expected_frames(False, False), (probe.FASTER_GRAYED, probe.SLOWER_GRAYED))

    def test_the_actions_and_levels_are_the_protocols(self):
        protocol = "Multiplayer/CoopCampaignTime.h"
        self.assertEqual([constant(protocol, name) for name in ("Pause", "FiveMinutes", "ThirtyMinutes", "SixtyMinutes")],
                         [probe.PAUSE, probe.FIVE, probe.THIRTY, probe.SIXTY])
        self.assertEqual(constant(protocol, "Applied"), probe.APPLIED)
        policy = "Ja2/FullEngineCoopClientMapTime.h"
        self.assertEqual({action: constant(policy, name) for action, name in
                          ((probe.FIVE, "FiveMinutes"), (probe.THIRTY, "ThirtyMinutes"), (probe.SIXTY, "SixtyMinutes"))},
                         probe.LEVEL)

    def test_the_negative_control_only_moves_the_first_click(self):
        self.assertTrue(probe.parse_arguments(["--miss-arrow"]).miss_arrow)
        self.assertFalse(probe.parse_arguments([]).miss_arrow)
        source = Path(probe.__file__).read_text(encoding="utf-8")
        self.assertIn('target = [leader_panel["faster_rect"][0] - 3, faster[1]] if args.miss_arrow else faster', source)
        self.assertEqual(source.count("*target"), 1)


if __name__ == "__main__":
    unittest.main()
