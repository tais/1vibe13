"""Exit-grid probe helpers parse exact map facts and publish one trigger per battle."""
from pathlib import Path
import tempfile
import unittest
from unittest import mock

import full_engine_coop_installed_exit_grid as exit_grid


class Managed:
    def __init__(self, lines):
        self.lines = lines


class PlayersTurnTests(unittest.TestCase):
    """A seeded victory needs the players' turn: an ambush starts on the enemy's."""

    def state(self, **change):
        return dict({"ready": True, "world": 2, "turn_serial": 5, "team": 0, "turn_based": True, "in_combat": True,
                     "commands_blocked": False, "interrupt_phase": 0}, **change)

    def test_the_players_may_act_on_their_own_turn_or_in_real_time(self):
        self.assertTrue(exit_grid.players_may_act([self.state(), self.state()]))
        calm = self.state(team=1, in_combat=False, turn_based=False)
        self.assertTrue(exit_grid.players_may_act([calm, calm]))
        for change in ({"team": 1}, {"ready": False}, {"commands_blocked": True}, {"interrupt_phase": 2}, {"turn_serial": 6}, {"world": 3}):
            with self.subTest(change=change):
                self.assertFalse(exit_grid.players_may_act([self.state(), self.state(**change)]))
        self.assertFalse(exit_grid.players_may_act([]))

    def test_a_fight_in_a_later_turn_than_the_won_one_is_a_second_wave(self):
        self.assertTrue(exit_grid.second_wave([self.state(), self.state()], 3))
        for states, turn in (([self.state(), self.state()], 5), ([self.state(), self.state(in_combat=False)], 3),
                             ([self.state(ready=False), self.state()], 3), ([self.state()], 3), ([], 3)):
            with self.subTest(states=states, turn=turn):
                self.assertFalse(exit_grid.second_wave(states, turn))

    def test_living_enemies_after_a_won_fight_are_reinforcements_of_the_same_turn(self):
        enemy = {"hostile": True, "in_sector": True, "life": 72}
        fighting = self.state(actors=[enemy])
        self.assertTrue(exit_grid.fight_goes_on([fighting, fighting]))
        for other in (self.state(actors=[dict(enemy, life=0)]), self.state(actors=[dict(enemy, hostile=False)]),
                      self.state(actors=[dict(enemy, in_sector=False)]), self.state(actors=[enemy], in_combat=False),
                      self.state(actors=[])):
            self.assertFalse(exit_grid.fight_goes_on([fighting, other]))
        self.assertFalse(exit_grid.fight_goes_on([fighting]))

    def test_the_wait_takes_the_first_playable_turn_and_names_a_fight_that_never_gets_there(self):
        enemy, ours = self.state(team=1), self.state(turn_serial=6)
        offered = mock.patch("full_engine_coop_installed_surrender.answer_if_offered", return_value=False)
        with mock.patch.object(exit_grid, "_states", side_effect=[[enemy, enemy], [ours, ours]]), \
                mock.patch.object(exit_grid.time, "sleep"), offered as answer:
            self.assertEqual(exit_grid.wait_players_turn([], lambda: None, 5), [ours, ours])
            self.assertEqual([call.args[3] for call in answer.call_args_list], ["continue-fighting"])
        with mock.patch.object(exit_grid, "_states", return_value=[enemy, enemy]), mock.patch.object(exit_grid.time, "sleep"), offered:
            with self.assertRaisesRegex(exit_grid.SmokeFailure, "never got to act"):
                exit_grid.wait_players_turn([], lambda: None, 0.05)

    def interrupted(self, *eligible, serial=4):
        mercs = [{"slot": slot, "inc": 1, "life": 80, "active": True, "in_sector": True, "team": 0, "hostile": False,
                  "interrupt_eligible": slot in eligible} for slot in (0, 1)]
        return [self.state(interrupt_phase=2, interrupt_serial=serial, actors=mercs, assigned=[[owner, 1]]) for owner in (0, 1)]

    def test_each_merc_with_an_interrupt_passes_once_per_grant(self):
        both = self.interrupted(0, 1)
        self.assertEqual(exit_grid.interrupt_to_pass(both, set()), (0, (0, 1)))
        self.assertEqual(exit_grid.interrupt_to_pass(both, {(4, (0, 1))}), (1, (1, 1)))
        self.assertIsNone(exit_grid.interrupt_to_pass(both, {(4, (0, 1)), (4, (1, 1))}))
        self.assertEqual(exit_grid.interrupt_to_pass(both, {(3, (0, 1))}), (0, (0, 1)))
        self.assertIsNone(exit_grid.interrupt_to_pass([self.state(), self.state()], set()))
        self.assertIsNone(exit_grid.interrupt_to_pass([self.interrupted(0)[0], self.interrupted(0, serial=5)[1]], set()))

    def test_the_wait_passes_an_interrupt_and_goes_on_to_the_players_turn(self):
        ours = self.state(turn_serial=6)
        probe = mock.Mock()
        probe.receive.return_value = {"kind": "pass_interrupt", "submitted": True}
        evidence = {}
        with mock.patch.object(exit_grid, "_states", side_effect=[self.interrupted(1), self.interrupted(1), [ours, ours]]), \
                mock.patch.object(exit_grid.time, "sleep"):
            self.assertEqual(exit_grid.wait_players_turn([None, probe], lambda: None, 5, evidence), [ours, ours])
        probe.send.assert_called_once_with("PASS_INTERRUPT", 1, 1, 4)
        self.assertEqual([(one["client"], one["merc"], one["serial"]) for one in evidence["passes"]], [(1, [1, 1], 4)])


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
