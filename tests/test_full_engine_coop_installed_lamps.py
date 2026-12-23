"""Lamp probe helpers."""
import contextlib
import io
import unittest

import full_engine_coop_installed_lamps as lamps

SERVER = {"columns": 3, "ambient": 12, "lamps": 1, "land": "CC5C-C", "roof": "--C---"}


class LampsProbeTests(unittest.TestCase):
    def test_the_same_light_has_no_differences(self):
        self.assertEqual(lamps.differences(SERVER, dict(SERVER)), [])

    def test_every_other_shade_is_found_on_land_and_roof(self):
        dark = dict(SERVER, land="CCCC-C", roof="--5---")
        self.assertEqual(lamps.differences(SERVER, dark), [["land", 2, "5", "C"], ["roof", 2, "C", "5"]])

    def test_another_map_is_a_difference(self):
        self.assertTrue(lamps.differences(SERVER, dict(SERVER, columns=6)))
        self.assertTrue(lamps.differences(SERVER, dict(SERVER, land="CC5C-")))

    def test_lit_tiles_are_brighter_than_the_sky(self):
        self.assertEqual(lamps.lit(SERVER), [2])
        self.assertEqual(lamps.lit(dict(SERVER, ambient=5)), [])

    def test_the_test_hosts_lines(self):
        self.assertEqual(lamps.CLOCK.search("[co-op entry test] scenario 3: clock 20:58")[2], "20")
        self.assertEqual(lamps.FLARE.search("[co-op entry test] scenario 9: flare grid=1200 burns=1")[3], "1")

    def test_arguments(self):
        self.assertEqual(lamps.parse_arguments([]).sector, [5, 3])
        for wrong in (["--timeout-seconds", "0"], ["--sector", "Q1"]):
            with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
                lamps.parse_arguments(wrong)


if __name__ == "__main__":
    unittest.main()
