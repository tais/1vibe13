"""Rooms probe helpers."""
import unittest

import full_engine_coop_installed_rooms as rooms

RECORD = {"seen": [2, 9], "rooms": [[2, 4, 0, 4, [100, 101]], [5, 6, 6, 0, [510, 511]], [7, 3, 3, 0, [205, 206]],
                                    [8, 2, 0, 0, [120]], [9, 5, 0, 0, [300]]]}


class RoomsProbeTests(unittest.TestCase):
    def test_matching_roofs(self):
        self.assertEqual(rooms.wrong_roofs(RECORD), {"covered": [], "open": []})

    def test_a_seen_room_still_covered_and_an_unseen_one_open(self):
        record = {"seen": [5], "rooms": RECORD["rooms"]}
        self.assertEqual(rooms.wrong_roofs(record), {"covered": [5], "open": [2]})

    def test_candidates_are_unseen_roofed_and_nearest_first(self):
        self.assertEqual(rooms.candidates(RECORD, 100, 204), [(7, [205, 206]), (5, [510, 511])])

    def test_arguments(self):
        self.assertEqual(rooms.parse_arguments([]).timeout_seconds, 240)
        self.assertIsNone(rooms.parse_arguments([]).room)
        for wrong in (["--timeout-seconds", "0"], ["--room", "0"]):
            with self.assertRaises(SystemExit):
                rooms.parse_arguments(wrong)


if __name__ == "__main__":
    unittest.main()
