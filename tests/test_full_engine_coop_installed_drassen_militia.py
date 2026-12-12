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

    def test_the_servers_map_lines_are_read_by_revision(self):
        text = ("[dedicated] campaign map r1 militia=0,0,0 sectors=0 any=0 training=0 unavailable\n"
                "[dedicated] campaign map r2 militia=0,0,0 sectors=0 any=0 training=1\n"
                "other output\n"
                "[dedicated] campaign map r3 militia=8,2,0 sectors=1 any=1 training=0\n")
        lines = drassen.map_lines(text)
        self.assertEqual(sorted(lines), [1, 2, 3])
        self.assertFalse(lines[1]["available"])
        self.assertTrue(lines[2]["training"] and lines[2]["available"] and not lines[2]["any"])
        self.assertEqual(lines[3], {"totals": [8, 2, 0], "sectors": 1, "any": True, "training": False,
                                    "available": True})
        self.assertEqual(drassen.map_lines("[dedicated] campaign map r4 militia=1,2 sectors=1 any=1 training=0\n"),
                         {})

    def test_the_drawn_militia_predicate(self):
        def value(sector, drawn_kinds, held=1, militia_on=True, note=False):
            boxes = sum(drassen.militia_boxes(sector))
            return {"filters": {"militia": militia_on},
                    "militia": {"known": True, "any": True, "training": False, "sector": sector, "held": held,
                                "drawn": sum(drawn_kinds), "drawn_kinds": drawn_kinds, "drawn_sector": boxes,
                                "note": {"shown": note, "text": ""}}}
        self.assertTrue(drassen.militia_drawn(value([12, 0, 0], [3, 0, 0]), 12))
        self.assertFalse(drassen.militia_drawn(value([12, 0, 0], [3, 0, 0]), 11))
        self.assertFalse(drassen.militia_drawn(value([12, 0, 0], [3, 0, 0]), None))
        self.assertFalse(drassen.militia_drawn(value([12, 0, 0], [2, 0, 0]), 12))
        self.assertTrue(drassen.militia_drawn(value([12, 0, 0], [5, 0, 0], held=2), 12))
        self.assertFalse(drassen.militia_drawn(value([12, 0, 0], [3, 0, 0], militia_on=False), 12))
        self.assertFalse(drassen.militia_drawn(value([12, 0, 0], [3, 0, 0], note=True), 12))


if __name__ == "__main__":
    unittest.main()
