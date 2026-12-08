"""Drassen leg probe helpers."""
import unittest

import full_engine_coop_installed_drassen_leg as leg

MOVES = {leg.KEY_NORTH: (0, -1), leg.KEY_SOUTH: (0, 1), leg.KEY_WEST: (-1, 0), leg.KEY_EAST: (1, 0)}


def walk(destination, target, squad):
    """The keys the probe presses, against a cursor that starts on the squad's sector."""
    keys = []
    for _ in range(32):
        key = leg.next_key(destination, target, squad)
        if key is None:
            return keys
        keys.append(key)
        x, y = squad if destination == [0, 0] else destination
        dx, dy = MOVES[key]
        destination = [x + dx, y + dy]
    raise AssertionError("the cursor never reached the target")


class DrassenLegProbeTests(unittest.TestCase):
    def test_omerta_to_the_airport_is_three_south_four_east(self):
        self.assertEqual(walk([0, 0], leg.D13, leg.A9), [leg.KEY_SOUTH] * 3 + [leg.KEY_EAST] * 4)

    def test_a_reorder_starts_from_where_the_battle_left_the_squad(self):
        self.assertEqual(walk([0, 0], leg.D13, [11, 4]), [leg.KEY_EAST] * 2)
        self.assertEqual(walk([0, 0], leg.D13, [14, 5]), [leg.KEY_NORTH, leg.KEY_WEST])
        self.assertEqual(walk([12, 4], leg.D13, [9, 1]), [leg.KEY_EAST])
        self.assertEqual(walk(leg.D13, leg.D13, [9, 1]), [])

    def test_the_keys_are_the_clients_arrow_keys(self):
        # tests/full_engine_coop_installed_client.cpp: {TAB, '[', UPARROW, DNARROW, LEFTARROW, RIGHTARROW, ...}
        self.assertEqual((leg.KEY_NORTH, leg.KEY_SOUTH, leg.KEY_WEST, leg.KEY_EAST), (3, 4, 5, 6))


if __name__ == "__main__":
    unittest.main()
