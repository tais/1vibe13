"""Map probe helpers."""
import unittest

import full_engine_coop_installed_maps as maps


def reply(**changes):
    value = {"exists": True, "parsed": "success", "built": "success", "left_out": 0}
    value.update(changes)
    return value


class MapProbeTests(unittest.TestCase):
    def test_every_name_a_sector_can_have(self):
        names = maps.map_files()
        self.assertEqual(len(names), len(set(names)))
        self.assertEqual(len(names), 16 * 16 * 4 * 2 + 1)
        for name in ("A9.DAT", "A10_B1.DAT", "P3.DAT", "P3_M.DAT", "C13_A.DAT", "P16_B3_A.DAT"):
            self.assertIn(name, names)

    def test_a_map_that_is_not_installed_is_no_problem(self):
        self.assertEqual(maps.map_problem({"exists": False}), "")

    def test_what_is_wrong_with_a_map(self):
        self.assertEqual(maps.map_problem(reply()), "")
        self.assertEqual(maps.map_problem(reply(left_out=51)), "")
        self.assertEqual(maps.map_problem(reply(built="static map layer insertion failed")), "static map layer insertion failed")
        self.assertEqual(maps.map_problem(reply(parsed="truncated", built="not tried")), "truncated")

    def test_timeout_bounds(self):
        with self.assertRaises(SystemExit):
            maps.parse_arguments(["--timeout-seconds", "0"])


if __name__ == "__main__":
    unittest.main()
