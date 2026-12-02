"""Fire-preview probe helpers."""
import unittest
from unittest import mock

import full_engine_coop_installed_fire_preview as fire_preview


class FirePreviewProbeTests(unittest.TestCase):
    def test_the_drawn_line_is_read_back(self):
        text = "Fire target 40:9 grid 1234 level 0 | aim 0 of 4 | hit 63% | AP 8 of 22 | click to fire, right-click aim"
        self.assertEqual(fire_preview.shown_numbers(text), (63, 8, 22))

    def test_a_refused_or_unanswered_line_has_no_numbers(self):
        self.assertIsNone(fire_preview.shown_numbers(
            "Fire target 40:9 grid 1234 level 0 | aim 0 of 4 | hit 63% | AP 30 of 22 | can't fire now, right-click cancels"))
        self.assertIsNone(fire_preview.shown_numbers("Fire target 40:9 grid 1234 level 0 | aim 0 | click to fire, right-click aim"))
        self.assertIsNone(fire_preview.shown_numbers(None))

    def test_points_settle_only_once_both_clients_agree_below_the_start(self):
        sequence = iter([(100, 100), (100, 69), (69, 69), (69, 69)])

        def states(probes, deadline, guard):
            values = next(sequence, (69, 69))
            return [{"actors": [{"slot": 1, "inc": 2, "pose": True, "ap": value}]} for value in values]

        with mock.patch.object(fire_preview, "_states", states), mock.patch.object(fire_preview.time, "sleep"):
            self.assertEqual(fire_preview.settled_points([None, None], None, 1e12, (1, 2), 100, settle=0.0), 69)

    def test_points_that_never_drop_do_not_settle(self):
        def states(probes, deadline, guard):
            return [{"actors": [{"slot": 1, "inc": 2, "pose": True, "ap": 100}]} for _ in range(2)]

        with mock.patch.object(fire_preview, "_states", states), mock.patch.object(fire_preview.time, "sleep"):
            self.assertIsNone(fire_preview.settled_points([None, None], None, 1e12, (1, 2), 100, settle=0.0,
                                                          within=0.05))


if __name__ == "__main__":
    unittest.main()
