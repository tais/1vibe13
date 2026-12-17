"""Door-action probe helpers."""
import unittest

import full_engine_coop_installed_door_actions as doors


SEED = ("[co-op entry test] locked door seeded: actor=0:1; door=21061; structure=3052; stand=21061; "
        "distance=105; kit=204")


class DoorActionProbeTests(unittest.TestCase):
    def test_parses_the_seed(self):
        self.assertEqual(doors.parse_seed("x\n" + SEED + "\n"),
                         {"actor": (0, 1), "door": 21061, "structure": 3052, "stand": 21061, "distance": 105, "kit": 204})
        self.assertIsNone(doors.parse_seed("[co-op entry test] nothing"))

    def test_lock_states_in_order(self):
        text = ("[co-op entry test] seeded door locked=1\n[x]\n[co-op entry test] seeded door locked=0\n")
        self.assertEqual(doors.lock_states(text), [1, 0])

    def test_owner_must_be_unique(self):
        states = [{"assigned": [[0, 1]]}, {"assigned": [[2, 3]]}]
        self.assertEqual(doors.owner_of(states, (0, 1)), 0)
        with self.assertRaises(doors.SmokeFailure):
            doors.owner_of([{"assigned": [[0, 1]]}, {"assigned": [[0, 1]]}], (0, 1))


    def test_a_door_shows_only_when_listed(self):
        state = {"doors": [[21061, 3052, False], [400, 7, True]]}
        self.assertTrue(doors.door_seen(state, 21061))
        self.assertFalse(doors.door_seen(state, 21062))
        self.assertFalse(doors.door_seen({}, 21061))

    def test_near_door_tiles_are_a_few_free_steps_away_nearest_the_merc_first(self):
        # 20 x 20 map: the door in the middle, the merc in a corner, a bystander three steps out.
        state = {"columns": 20, "rows": 20, "actors": [
            {"grid": 0, "level": 0, "life": 50}, {"grid": 213, "level": 0, "life": 50}]}
        tiles = doors.near_door_tiles(state, 0, 210)
        self.assertTrue(tiles)
        self.assertNotIn(213, tiles, "occupied tiles are never chosen")
        distances = [int(((tile // 20 - 10) ** 2 + (tile % 20 - 10) ** 2) ** 0.5) for tile in tiles]
        self.assertTrue(all(3 <= distance <= 5 for distance in distances), "close enough to see, too far to use")
        squared = [(tile // 20) ** 2 + (tile % 20) ** 2 for tile in tiles]
        self.assertEqual(squared, sorted(squared), "nearest to the merc first")


if __name__ == "__main__":
    unittest.main()
