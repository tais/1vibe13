"""Road-contract probe helpers: the options, the test host's counts and the gear left behind."""
import contextlib
import io
import unittest

import full_engine_coop_installed_road_contract as road

LINE = "[co-op entry test] {} {}: found={} nowhere={}\n"


class RoadContract(unittest.TestCase):
    def test_the_timeout_is_bounded(self):
        self.assertEqual(road.parse_arguments(["--timeout-seconds", "60"]).timeout_seconds, 60)
        for wrong in ("0", "901"):
            with self.subTest(wrong=wrong), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                road.parse_arguments(["--timeout-seconds", wrong])

    def test_the_counts_are_kept_apart(self):
        text = LINE.format("items", "9,1", 14, 0) + LINE.format("contracts", "20,0", 4, 0) + LINE.format("items", "9,1", 21, 1)
        self.assertEqual(road.counts(text, "items"), [(14, 0), (21, 1)])
        self.assertEqual(road.counts(text, "contracts"), [(4, 0)])

    def test_gear_lies_on_a_tile_in_the_sector(self):
        self.assertEqual(road.gear_problem((14, 1), (21, 1)), "")
        self.assertIn("no gear", road.gear_problem((14, 0), (14, 0)))
        self.assertIn("no tile", road.gear_problem((14, 0), (21, 7)))


if __name__ == "__main__":
    unittest.main()
