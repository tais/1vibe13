"""Exit-grid probe helpers parse exact map facts and publish one trigger per battle."""
from pathlib import Path
import tempfile
import unittest
from unittest import mock

import full_engine_coop_installed_exit_grid as exit_grid


class Managed:
    def __init__(self, lines):
        self.lines = lines


class ExitGridTests(unittest.TestCase):
    def test_exit_grids_filter_by_destination(self):
        server = Managed([
            "[co-op entry test] exit-grid source=12010 destination=10,1,1 grid=7311",
            "[co-op entry test] exit-grid source=100 destination=11,1,0 grid=55",
            "unrelated line",
        ])
        with mock.patch.object(exit_grid, "log_text", lambda managed: "\n".join(managed.lines)):
            self.assertEqual(exit_grid.exit_grids(server, (10, 1, 1)), [(12010, 7311)])
            self.assertEqual(exit_grid.exit_grids(server, (9, 1, 1)), [])

    def test_world_exit_blocks_keep_each_world_of_a_sector_apart(self):
        server = Managed([
            "[co-op entry test] world=2 sector=10,1,0 exits=0",
            "[co-op entry test] world=3 sector=10,1,1 exits=1",
            "[co-op entry test] exit-grid source=12010 destination=10,1,0 grid=7311",
            "[co-op entry test] world=4 sector=10,1,0 exits=1",
            "[co-op entry test] exit-grid source=7887 destination=10,1,1 grid=12722",
            "[co-op entry test] edge=north tiles=0",
        ])
        with mock.patch.object(exit_grid, "log_text", lambda managed: "\n".join(managed.lines)):
            self.assertEqual(exit_grid.world_exit_blocks(server, (10, 1, 0)), [[], [(7887, (10, 1, 1), 12722)]])
            self.assertEqual(exit_grid.world_exit_blocks(server, (10, 1, 1)), [[(12010, (10, 1, 0), 7311)]])
            self.assertEqual(exit_grid.world_exit_blocks(server, (9, 1, 0)), [])

    def test_may_hide_marks_the_tiles_drawn_in_front(self):
        columns = 160
        trapdoor = 49 * columns + 47
        # The squad's tiles after the climb up: south-east, east, south and
        # two east of south all stand in front of the trapdoor on the screen.
        for tile in (8048, 7888, 8047, 8049):
            self.assertTrue(exit_grid.may_hide(tile, trapdoor, columns), tile)
        # Behind it, or far enough to a side, a body cannot cover it.
        for tile in (trapdoor - 3 * columns - 3, trapdoor + 3, trapdoor + 3 * columns, trapdoor + 7 * columns + 7):
            self.assertFalse(exit_grid.may_hide(tile, trapdoor, columns), tile)

    def test_check_walk_requires_a_walk_that_ends_on_the_exit_tile(self):
        self.assertIsNone(exit_grid.check_walk([13362, 13202, 12882, 12562], 12562))
        self.assertIn("not seen", exit_grid.check_walk([13362], 12562))
        self.assertIn("already stood", exit_grid.check_walk([12562, 12562], 12562))
        self.assertIn("on 12722", exit_grid.check_walk([13362, 12722], 12562))

    def test_mercs_in_reads_the_first_marker_line(self):
        server = Managed([
            "[dedicated] hideout traversal accepted to (10,1,1) with 5 mercs",
            "[dedicated] exit-grid traversal accepted to (10,1,0) grid 8048 with 4 mercs",
            "[dedicated] exit-grid traversal accepted to (10,1,0) grid 8048 with 2 mercs",
        ])
        with mock.patch.object(exit_grid, "log_text", lambda managed: "\n".join(managed.lines)):
            self.assertEqual(exit_grid.mercs_in(server, "[dedicated] hideout traversal accepted to (10,1,1)"), 5)
            self.assertEqual(exit_grid.mercs_in(server, "[dedicated] exit-grid traversal accepted to (10,1,0)"), 4)
            with self.assertRaises(exit_grid.SmokeFailure):
                exit_grid.mercs_in(server, "[dedicated] leave-hideout traversal accepted to (10,1,0)")

    def test_seed_victory_publishes_exactly_one_world_bound_trigger(self):
        states = [{"ready": True, "world": 3, "turn_serial": 9}, {"ready": True, "world": 3, "turn_serial": 9}]
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            record = exit_grid.seed_victory(root, states, 2)
            self.assertEqual((root / "controlled-battle-trigger.txt").read_text(),
                             "JA2_COOP_CONTROLLED_BATTLE_V1 starter-victory 3 9\n")
            self.assertEqual(record, {"world": 3, "turn_serial": 9, "sequence": 2})
            with self.assertRaises(FileExistsError):
                exit_grid.seed_victory(root, states, 2)

    def test_seed_victory_requires_two_clients_on_one_world(self):
        with tempfile.TemporaryDirectory() as directory:
            for states in ([{"ready": True, "world": 3, "turn_serial": 1}],
                           [{"ready": True, "world": 3, "turn_serial": 1}, {"ready": True, "world": 4, "turn_serial": 1}],
                           [{"ready": False, "world": 3, "turn_serial": 1}, {"ready": True, "world": 3, "turn_serial": 1}]):
                with self.subTest(states=states), self.assertRaises(exit_grid.SmokeFailure):
                    exit_grid.seed_victory(Path(directory), states, 1)


if __name__ == "__main__":
    unittest.main()
