"""Fire-preview probe helpers."""
import unittest
from unittest import mock

import full_engine_coop_installed_fire_preview as fire_preview
from full_engine_coop_installed_cursor import TARGET, WALK
from full_engine_coop_installed_process_smoke import SmokeFailure


def cursor(kind=TARGET, ap=8, invalid=False, flash_ms=0, color=208, centred=True, point=(0, 0), chance=63,
           value=62, fill=20, box=(17, 17, 35, 35), left=0, top=0, interior=33, bar=True, option=True, number=True):
    return {"kind": "cursor", "cursor": kind, "decoration": {
        "box": list(box) if box else None,
        "number": {"shown": number, "value": ap, "invalid": invalid, "flash_ms": flash_ms, "color": color,
                   "centred": centred, "point": list(point), "drawn": number, "at": [12, 14]},
        "bar": {"shown": bar, "option": option, "chance": chance, "value": value, "drawn": bar, "left": left,
                "top": top, "interior": interior, "fill": fill}}}


class FirePreviewProbeTests(unittest.TestCase):
    def test_the_bar_settles_on_the_chance_or_one_below_after_a_rise(self):
        self.assertTrue(fire_preview.bar_settled(63, 63))
        self.assertTrue(fire_preview.bar_settled(62, 63))
        self.assertFalse(fire_preview.bar_settled(61, 63))
        self.assertFalse(fire_preview.bar_settled(64, 63))
        self.assertTrue(fire_preview.bar_settled(0, 0))

    def test_the_fill_is_stocks(self):
        self.assertEqual([fire_preview.bar_fill(value) for value in (0, 2, 3, 62, 63, 98, 99, 100, 255)],
                         [0, 0, 1, 20, 21, 32, 33, 33, 33])

    def test_a_bar_counts_only_when_composed_and_drawn(self):
        self.assertEqual(fire_preview.shown_bar(cursor())["chance"], 63)
        undrawn = cursor()
        undrawn["decoration"]["bar"]["drawn"] = False
        self.assertIsNone(fire_preview.shown_bar(undrawn))
        self.assertIsNone(fire_preview.shown_bar(cursor(bar=False)))
        self.assertIsNone(fire_preview.shown_bar({"kind": "cursor"}))

    def test_the_target_decoration_is_checked_as_stock_draws_it(self):
        preview = {"ap": 8, "available": 22, "chance": 63}
        number, bar = fire_preview.check_target_decoration(cursor(), preview)
        self.assertEqual((number["value"], bar["value"]), (8, 62))
        short = {"ap": 30, "available": 22, "chance": 63}
        fire_preview.check_target_decoration(cursor(ap=30, invalid=True, flash_ms=300, color=141), short)
        fire_preview.check_target_decoration(cursor(box=(24, 24, 49, 49), left=7, top=7), preview)   # one aim more
        for broken in (cursor(box=(24, 24, 49, 49)), cursor(kind=WALK), cursor(ap=9), cursor(centred=False), cursor(invalid=True),
                       cursor(chance=62), cursor(option=False), cursor(box=(17, 20, 35, 35)), cursor(left=1),
                       cursor(top=3), cursor(interior=32), cursor(fill=21), cursor(bar=False), cursor(number=False),
                       cursor(color=141)):
            with self.assertRaises(SmokeFailure, msg=str(broken)):
                fire_preview.check_target_decoration(broken, preview)

    def test_the_hosts_shot_placement_is_read_for_the_merc(self):
        log = ("[co-op entry test] shot placed: actor=3:4; target=40:9; grid=5000; target-grid=5163; distance=4; "
               "cost=29; ap=96; tried=12\n"
               "[co-op entry test] shot placed: actor=1:2; target=41:9; grid=6000; target-grid=6003; distance=3; "
               "cost=25; ap=90; tried=1\n")
        self.assertEqual(fire_preview.placement(log, (1, 2)), {"target": [41, 9], "grid": 6000, "target_grid": 6003,
                                                             "distance": 3, "cost": 25, "ap": 90})
        self.assertIsNone(fire_preview.placement(log, (5, 6)))

    def test_another_weapon_is_a_close_shot_and_is_spent_as_stock_does(self):
        self.assertTrue(fire_preview.parse_arguments(["--weapon", "rocket"]).close_shot)
        self.assertFalse(fire_preview.parse_arguments([]).close_shot)
        self.assertTrue(fire_preview.parse_arguments(["--weapon", "loaded", "--tank"]).tank)
        with mock.patch("sys.stderr"), self.assertRaises(SystemExit):
            fire_preview.parse_arguments(["--tank"])
        log = "[co-op entry test] weapon given: actor=1:2; kind=rocket; item=51; count=1; discarded=919\n"
        rocket = fire_preview.given_weapon(log, (1, 2))
        self.assertEqual(rocket, {"kind": "rocket", "item": 51, "count": 1, "discarded": 919})
        self.assertIsNone(fire_preview.given_weapon(log, (1, 3)))

        def inventory(item, count, *ground):
            slots = [{"item": 0, "count": 0} for _ in range(55)]
            slots[fire_preview.HAND] = {"item": item, "count": count}
            return {"slots": slots, "ground": {"items": [{"summary": {"item": entry}} for entry in ground]}}
        self.assertTrue(fire_preview.weapon_spent(rocket, inventory(0, 0, 919)))
        self.assertFalse(fire_preview.weapon_spent(rocket, inventory(0, 0)))
        self.assertFalse(fire_preview.weapon_spent(rocket, inventory(51, 1, 919)))
        knives = {"kind": "knife", "item": 38, "count": 3, "discarded": 0}
        self.assertTrue(fire_preview.weapon_spent(knives, inventory(38, 2)))
        self.assertFalse(fire_preview.weapon_spent(knives, inventory(38, 3)))
        self.assertIsNone(fire_preview.placement(
            "[co-op entry test] shot placement refused: actor=1:2; not the player's turn\n", (1, 2)))

    def test_an_actor_counts_as_drawn_only_with_a_pose(self):
        state = {"actors": [{"slot": 1, "inc": 2, "grid": 600, "pose": True},
                            {"slot": 40, "inc": 9, "grid": 700, "pose": False}]}
        self.assertEqual(fire_preview.drawn_at(state, (1, 2)), 600)
        self.assertIsNone(fire_preview.drawn_at(state, [40, 9]))
        self.assertIsNone(fire_preview.drawn_at(state, (5, 5)))
        self.assertIsNone(fire_preview.drawn_at({}, (1, 2)))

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
