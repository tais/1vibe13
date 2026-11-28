"""Drassen militia probe helpers."""
import unittest

import full_engine_coop_installed_drassen_militia as drassen


class DrassenMilitiaProbeTests(unittest.TestCase):
    def test_the_seed_line_is_parsed_exactly(self):
        seed = drassen.parse_seed("x\n[co-op entry test] drassen seeded: group=30; leader=0:1; loyalty=100; "
                                  "volunteers=999999; balance=19140\n")
        self.assertEqual(seed, {"group": 30, "leader": [0, 1], "loyalty": 100, "volunteers": 999999,
                                "balance": 19140})
        self.assertIsNone(drassen.parse_seed("[co-op entry test] drassen seeded: group=30"))

    def test_the_last_militia_count_wins(self):
        self.assertIsNone(drassen.militia_count("nothing yet"))
        text = ("[co-op entry test] drassen militia: 0; clock=111611\n"
                "[co-op entry test] drassen militia: 10; clock=118811\n")
        self.assertEqual(drassen.militia_count(text), 10)
        self.assertEqual(drassen.militia_count("[co-op entry test] drassen militia: 0; clock=1\n"), 0)


if __name__ == "__main__":
    unittest.main()
