"""Move-preview probe helpers."""
import unittest
from unittest import mock

import full_engine_coop_installed_move_preview as move_preview


class MovePreviewProbeTests(unittest.TestCase):
    def test_the_drawn_line_is_read_back(self):
        self.assertEqual(move_preview.shown_price("Move to grid 45 | AP 16 of 22"), (45, 16, 22, True))
        self.assertEqual(move_preview.shown_price("Move to grid 45 | AP 30 of 22 | too few points | Bleeding 12"),
                         (45, 30, 22, False))
        self.assertEqual(move_preview.shown_price("Move to grid 45 | AP 16 of 22 | Bleeding 12"), (45, 16, 22, True))

    def test_other_lines_have_no_price(self):
        self.assertIsNone(move_preview.shown_price("Bleeding 12 | Kit points 80"))
        self.assertIsNone(move_preview.shown_price("Fire target 40:9 grid 1234 level 0 | aim 0 | AP 8 of 22"))
        self.assertIsNone(move_preview.shown_price(""))
        self.assertIsNone(move_preview.shown_price(None))

    def test_tiles_are_free_on_the_map_and_away_from_enemies_first(self):
        # 10 x 10 map, merc at row 5 column 5, an enemy two rows below him.
        state = {"columns": 10, "rows": 10, "actors": [
            {"grid": 55, "level": 0, "life": 50, "hostile": False},
            {"grid": 75, "level": 0, "life": 50, "hostile": True},
            {"grid": 25, "level": 0, "life": 50, "hostile": False},
            {"grid": 22, "level": 1, "life": 50, "hostile": False}]}
        merc = state["actors"][0]
        tiles = move_preview.candidate_tiles(state, merc)
        self.assertNotIn(25, tiles, "a tile a merc stands on is not free")
        self.assertIn(22, tiles, "a merc on the roof does not take the ground tile")
        self.assertEqual(tiles[0], 22, "the tiles farthest from the enemy come first")
        self.assertEqual(len(tiles), 7)
        edge = dict(merc, grid=1)
        self.assertTrue(all(0 <= tile < 100 for tile in move_preview.candidate_tiles(state, edge)))
        self.assertEqual(len(move_preview.candidate_tiles(state, edge)), 3, "tiles off the map are left out")

    def test_arrival_settles_once_both_clients_agree_on_the_tile(self):
        sequence = iter([((55, 100), (55, 100)), ((58, 84), (57, 88)), ((58, 84), (58, 84)), ((58, 84), (58, 84))])

        def states(probes, deadline, guard):
            values = next(sequence, ((58, 84), (58, 84)))
            return [{"actors": [{"slot": 1, "inc": 2, "pose": True, "grid": grid, "ap": ap}]} for grid, ap in values]

        with mock.patch.object(move_preview, "_states", states), mock.patch.object(move_preview.time, "sleep"):
            self.assertEqual(move_preview.settled_arrival([None, None], None, 1e12, (1, 2), 58, 100, settle=0.0), 84)

    def test_a_merc_stopped_short_never_settles(self):
        def states(probes, deadline, guard):
            return [{"actors": [{"slot": 1, "inc": 2, "pose": True, "grid": 57, "ap": 88}]} for _ in range(2)]

        with mock.patch.object(move_preview, "_states", states), mock.patch.object(move_preview.time, "sleep"):
            self.assertIsNone(move_preview.settled_arrival([None, None], None, 1e12, (1, 2), 58, 100, settle=0.0,
                                                           within=0.05))


if __name__ == "__main__":
    unittest.main()
