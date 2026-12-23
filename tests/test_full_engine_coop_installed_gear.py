"""Worn-gear probe helpers."""
import unittest

import full_engine_coop_installed_gear as gear


def slot(index, item=0, count=0, support=0):
    return {"slot": index, "item": item, "count": count, "condition": 90 if item else 0, "support": support,
            "status_kind": 1, "resource_total": 0}


def inventory(filled, ground=(), actor=(3, 7)):
    slots = [slot(index, *filled.get(index, ())) for index in range(55)]
    return {"actor": list(actor), "new_inventory": True, "slots": slots,
            "ground": {"items": [{"summary": {"item": item}} for item in ground]}}


def state(entry, life=80, level=0):
    actor = {"slot": entry["actor"][0], "inc": entry["actor"][1], "life": life, "level": level, "pose": True}
    return {"inventories": [entry], "actors": [actor]}


WORN = {5: (3, 1, 1), 7: (434, 1, 1), 21: (71, 2, 1), 30: (201, 1, 1), 40: (71, 1, 1)}


class GearProbeTests(unittest.TestCase):
    def test_every_pocket_belongs_to_one_piece_of_gear(self):
        pockets = [pocket for group in gear.POCKETS.values() for pocket in group]
        self.assertEqual(sorted(pockets), list(range(14, 55)))

    def test_what_the_gear_holds(self):
        entry = inventory(WORN)
        self.assertEqual(sorted(gear.carried(entry)), [5, 7, 21, 30, 40])
        self.assertEqual(sorted(gear.held_by_gear(entry, 7)), [21, 30])
        self.assertEqual(sorted(gear.held_by_gear(entry, 9)), [40])
        self.assertEqual(gear.lying(inventory({}, (9, 4))), [9, 4])

    def test_candidates(self):
        self.assertEqual(gear.candidates([state(inventory(WORN))]), [(0, (3, 7), 7)])
        both = {**WORN, 9: (429, 1, 1)}
        self.assertEqual(gear.candidates([state(inventory(both))]), [(0, (3, 7), 7), (0, (3, 7), 9)])
        opaque = {**WORN, 30: (201, 1, 2)}
        for entry in (inventory({**WORN, 5: ()}), inventory(WORN, (9,)), inventory(opaque), inventory({**WORN, 7: (434, 1, 2)})):
            self.assertEqual(gear.candidates([state(entry)]), [])
        self.assertEqual(gear.candidates([state(inventory(WORN), life=10)]), [])
        self.assertEqual(gear.candidates([state(inventory(WORN), level=1)]), [])

    def test_arguments(self):
        self.assertEqual(gear.parse_arguments([]).timeout_seconds, 240)
        with self.assertRaises(SystemExit):
            gear.parse_arguments(["--timeout-seconds", "0"])


if __name__ == "__main__":
    unittest.main()
