"""Complex-items probe helpers."""
from pathlib import Path
import unittest

import full_engine_coop_installed_complex_items as complex_items

SEED = {"actor": (0, 1), "gun": 1, "attachment": 207, "attached": 1, "key": 271, "grenade": 131, "pocket": 26,
        "grid": None, "ground_grid": None}
ENTRY = Path(__file__).resolve().parent / "full_engine_coop_installed_entry.cpp"


class ComplexItemsProbeTests(unittest.TestCase):
    def test_seed_line(self):
        text = ("[co-op entry test] complex items seeded: actor=0:1; gun=1; attachment=207; attached=1; "
                "key=271; grenade=131; pocket=26")
        self.assertEqual(complex_items.parse_seed(text), SEED)
        walk = complex_items.parse_seed(text + "; grid=6133; ground-grid=6616")
        self.assertEqual((walk["grid"], walk["ground_grid"], walk["pocket"]), (6133, 6616, 26))

    def test_the_host_prints_the_lines_the_probe_reads(self):
        entry = ENTRY.read_text(encoding="utf-8")
        self.assertIn('"pocket=%d; grid=%d; ground-grid=%d\\n"', entry)
        self.assertIn('std::strcmp(complexItems, "walk") == 0', entry)

    def test_markers_are_read_by_tile(self):
        inventory = {"nearby_loot": {"truncated": False, "markers": [{"grid": 6616, "level": 0, "medical": False}]}}
        self.assertTrue(complex_items.marked(inventory, 6616))
        self.assertFalse(complex_items.marked(inventory, 6617))
        self.assertFalse(complex_items.marked({}, 6616))

    def test_receipts_keep_each_newer_commands_last_status(self):
        seen = {}
        complex_items.receipts_seen(seen, {"receipt": {"command": 4, "status": 3}}, 4)
        self.assertEqual(seen, {})
        complex_items.receipts_seen(seen, {"receipt": {"command": 5, "status": 1}}, 4)
        complex_items.receipts_seen(seen, {"receipt": {"command": 5, "status": 3}}, 4)
        complex_items.receipts_seen(seen, {"receipt": None}, 4)
        complex_items.receipts_seen(seen, {"receipt": {"command": 6, "status": 3}}, 4)
        self.assertEqual(seen, {5: 3, 6: 3})

    def test_walk_is_a_flag(self):
        self.assertFalse(complex_items.parse_arguments([]).walk)
        self.assertTrue(complex_items.parse_arguments(["--walk"]).walk)

    def test_support_and_ground_lookups(self):
        inventory = {"actor": [0, 1], "slots": [{"slot": 0, "item": 1, "support": 1},
                                                {"slot": 20, "item": 271, "support": 1},
                                                {"slot": 21, "item": 131, "support": 2},
                                                {"slot": 22, "item": 5, "support": 2}],
                     "ground": {"items": [{"id": [9, 3], "summary": {"item": 131}}]}}
        self.assertEqual(complex_items.loot_support(inventory, SEED), {1: 1, 271: 1, 131: 2})
        self.assertEqual(complex_items.ground_grenade(inventory, 131), ((9, 3), {"item": 131}))
        self.assertEqual(complex_items.ground_grenade(inventory, 999), (None, None))
        self.assertIs(complex_items.inventory_of({"inventories": [inventory]}, (0, 1)), inventory)

    def test_carried_counts_the_item_over_every_slot(self):
        inventory = {"slots": [{"slot": 5, "item": 131, "count": 1}, {"slot": 21, "item": 131, "count": 3},
                               {"slot": 22, "item": 5, "count": 2}, {"slot": 23, "item": 0, "count": 0}]}
        self.assertEqual(complex_items.carried(inventory, 131), 4)
        self.assertEqual(complex_items.carried(inventory, 999), 0)


if __name__ == "__main__":
    unittest.main()
