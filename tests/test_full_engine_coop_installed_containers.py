"""Containers probe helpers."""
import unittest

import full_engine_coop_installed_containers as containers
from full_engine_coop_installed_process_smoke import SmokeFailure

LINE = ("noise\n[co-op entry test] furniture loot seeded: mode=table; actor=3:7; tile=18143; action=18144; "
        "height=25; items=201,37\n")
INVENTORY = {"actor": [3, 7], "slots": [{"slot": 0, "item": 201, "count": 2}, {"slot": 1, "item": 37, "count": 1},
                                        {"slot": 2, "item": 201, "count": 1}, {"slot": 3, "item": 0, "count": 0}],
             "nearby_loot": {"truncated": False, "markers": [{"grid": 18143, "height": 2, "container": False}]}}


class ContainersProbeTests(unittest.TestCase):
    def test_seed_line(self):
        self.assertEqual(containers.parse_seed(LINE), {"mode": "table", "actor": (3, 7), "tile": 18143, "action": 18144,
                                                       "height": 25, "items": [201, 37]})
        self.assertIsNone(containers.parse_seed(LINE.replace("height=25", "height=-1")))
        self.assertIsNone(containers.parse_seed(""))
        closed = LINE.replace("mode=table", "mode=closed").replace("height=25", "height=0").strip() + "; near=18147; room=60\n"
        self.assertEqual((containers.parse_seed(closed)["mode"], containers.parse_seed(closed)["near"]), ("closed", 18147))
        self.assertEqual(containers.parse_seed(closed.replace("closed", "locked"))["mode"], "locked")

    def test_only_a_crate_counts_as_one(self):
        state = {"doors": [[18143, 5, True, False, 0], [18144, 6, True, True, 1], [18145, 7, False, True, 0]]}
        self.assertIsNone(containers.crate_of(state, 18143))
        self.assertEqual(containers.crate_of(state, 18144), (True, containers.TAKEABLE))
        self.assertEqual(containers.crate_of(state, 18145), (False, 0))
        self.assertIsNone(containers.crate_of({}, 18144))

    def test_what_the_merc_carries_and_sees(self):
        self.assertEqual(containers.carried(INVENTORY, [201, 37, 5]), [3, 1, 0])
        self.assertEqual(containers.private_marker(INVENTORY, 18143)["height"], 2)
        self.assertIsNone(containers.private_marker(INVENTORY, 18144))
        state = {"inventories": [INVENTORY]}
        self.assertIs(containers.inventory_of(state, (3, 7)), INVENTORY)
        with self.assertRaises(SmokeFailure):
            containers.inventory_of(state, (3, 8))

    def test_the_money_a_merc_carries(self):
        slots = [{"slot": 4, "status_kind": 1, "resource_total": 0}, {"slot": 16, "status_kind": 5, "resource_total": 750}]
        self.assertEqual(containers.purse({"slots": slots}), [(16, 750)])
        self.assertEqual(containers.purse({"slots": slots[:1]}), [])

    def test_points_a_person_covers_are_left_out(self):
        # The third lies just above the head of somebody who may stand up.
        points = [[713, 211], [728, 216], [700, 150], [700, 140]]
        self.assertEqual(containers.clear_points(points, [[690, 170, 712, 230]]), [[728, 216], [700, 140]])
        self.assertEqual(containers.clear_points(points, []), points)

    def test_steps_do_not_wrap_a_row(self):
        self.assertEqual(containers.steps(160, 18143, 18144), (0, 1))
        self.assertEqual(containers.steps(160, 18143, 17983), (1, 0))
        self.assertEqual(containers.steps(160, 159, 160), (1, 159))

    def test_arguments(self):
        self.assertEqual(containers.parse_arguments([]).mode, "table")
        self.assertEqual(containers.parse_arguments(["--mode", "open"]).timeout_seconds, 240)
        for mode in ("locked", "owned", "money"):
            self.assertEqual(containers.parse_arguments(["--mode", mode]).mode, mode)
        for wrong in (["--timeout-seconds", "0"], ["--mode", "shut"]):
            with self.assertRaises(SystemExit):
                containers.parse_arguments(wrong)


if __name__ == "__main__":
    unittest.main()
