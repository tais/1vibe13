"""Bayonet probe helpers."""
import unittest
from unittest import mock

import full_engine_coop_installed_bayonet as bayonet


def _actor(slot, inc, item, mode, grid=0):
    return {"slot": slot, "inc": inc, "weapon_mode": mode, "primary": {"item": item}, "grid": grid}


def _lane_line(text, seq=0, color=None, priority=None):
    return {"seq": seq, "color": bayonet.FEEDBACK_COLOR if color is None else color,
            "priority": bayonet.FEEDBACK_PRIORITY if priority is None else priority,
            "text": [ord(character) for character in text]}


_CENTRED = {"shown": True, "text": bayonet.REFUSAL_LINE, "box": [483, bayonet.UI_MESSAGE_TOP, 400, 30]}


def _refusal_shown(sender_replies, other_reply, within=1.0):
    """refusal_shown against scripted MESSAGES replies; the last one repeats."""
    replies = {"a": iter(sender_replies), "b": iter([other_reply])}
    last = {}

    def fake(probe, guard, deadline):
        last[probe] = next(replies[probe], last.get(probe))
        return last[probe]

    with mock.patch.object(bayonet, "messages", side_effect=fake), \
            mock.patch.object(bayonet, "LANE_WATCH_SECONDS", 0.05), mock.patch.object(bayonet.time, "sleep"):
        return bayonet.refusal_shown(["a", "b"], None, 0, 0, float("inf"), 1366, within=within)


class BayonetProbeTests(unittest.TestCase):
    def test_refusal_lines_count_only_the_clients_own_feedback_lines(self):
        line = bayonet.REFUSAL_LINE
        reply = {"lines": [_lane_line(line), _lane_line(line, seq=7), _lane_line(line, color=1),
                           _lane_line(line, priority=1), _lane_line("The turn changed meanwhile. Try again."),
                           _lane_line(line)]}
        self.assertEqual(bayonet.refusal_lines(reply), 2)
        self.assertEqual(bayonet.refusal_lines({}), 0)

    def test_the_ui_message_must_show_the_line_centred_where_stock_puts_it(self):
        line = bayonet.REFUSAL_LINE
        self.assertTrue(bayonet.ui_message_centred(_CENTRED, line, 1366))
        self.assertFalse(bayonet.ui_message_centred(dict(_CENTRED, shown=False), line, 1366))
        self.assertFalse(bayonet.ui_message_centred(dict(_CENTRED, text="x"), line, 1366))
        self.assertFalse(bayonet.ui_message_centred(dict(_CENTRED, box=[480, 150, 400, 30]), line, 1366))
        self.assertFalse(bayonet.ui_message_centred(dict(_CENTRED, box=[483, 151, 400, 30]), line, 1366))
        self.assertFalse(bayonet.ui_message_centred(None, line, 1366))

    def test_a_refusal_shows_once_on_the_senders_lane_and_ui_message_only(self):
        line = _lane_line(bayonet.REFUSAL_LINE)
        shown = _refusal_shown([{"lines": []}, {"lines": [line], "ui_message": _CENTRED}], {"lines": []})
        self.assertEqual(shown["lane_lines"], 1)
        self.assertEqual(shown["ui_message"], _CENTRED)
        with self.assertRaisesRegex(bayonet.SmokeFailure, "showed again"):
            _refusal_shown([{"lines": [line], "ui_message": _CENTRED},
                            {"lines": [line, line], "ui_message": _CENTRED}], {"lines": []})
        with self.assertRaisesRegex(bayonet.SmokeFailure, "other client"):
            _refusal_shown([{"lines": [line], "ui_message": _CENTRED}], {"lines": [line]})
        with self.assertRaisesRegex(bayonet.SmokeFailure, "UI message never"):
            _refusal_shown([{"lines": [line], "ui_message": {"shown": False}}], {"lines": []}, within=0.05)
        with self.assertRaisesRegex(bayonet.SmokeFailure, "lane never"):
            _refusal_shown([{"lines": [], "ui_message": _CENTRED}], {"lines": []}, within=0.05)

    def test_seed_and_placement_lines(self):
        text = ("[co-op entry test] combat bayonet seeded: mercs=4; gun=12; bayonet=37; mode=9; magazine=30\n"
                "[co-op entry test] combat bayonet placed: actor=2:3; grid=6291; enemy=263:10; enemy-grid=6611\n")
        self.assertEqual(bayonet.parse_seed(text),
                         {"mercs": 4, "gun": 12, "bayonet": 37, "mode": 9, "magazine": 30})
        self.assertEqual(bayonet.parse_placement(text),
                         {"actor": (2, 3), "grid": 6291, "enemy": (263, 10), "enemy_grid": 6611})
        self.assertIsNone(bayonet.parse_seed("[co-op entry test] combat burst seeded: mercs=4; item=4"))
        self.assertIsNone(bayonet.parse_placement(text.splitlines()[0]))

    def test_every_controlled_merc_must_show_the_gun_in_the_bayonet_mode_on_both_clients(self):
        actors = [_actor(0, 1, 8, 9), _actor(1, 2, 8, 9)]
        states = [{"assigned": [[0, 1]], "actors": actors}, {"assigned": [[1, 2]], "actors": actors}]
        self.assertTrue(bayonet.armed_with_bayonet(states, 8))
        single = [_actor(0, 1, 8, 9), _actor(1, 2, 8, 0)]
        self.assertFalse(bayonet.armed_with_bayonet([states[0], {"assigned": [[1, 2]], "actors": single}], 8))
        self.assertFalse(bayonet.armed_with_bayonet(states, 5))
        self.assertFalse(bayonet.armed_with_bayonet([{"assigned": [[0, 1]], "actors": actors}] * 2, 8))

    def test_tiles_apart_counts_king_moves(self):
        cols = bayonet.WORLD_COLS
        centre = 80 * cols + 80
        self.assertEqual(bayonet.tiles_apart(centre, centre), 0)
        for neighbour in (centre + 1, centre - cols, centre + cols + 1, centre - cols + 1):
            self.assertEqual(bayonet.tiles_apart(centre, neighbour), 1, neighbour)
        for two in (centre + 2, centre - 2 * cols, centre + 2 * cols + 2, centre + 2 * cols - 1):
            self.assertEqual(bayonet.tiles_apart(centre, two), 2, two)
        self.assertEqual(bayonet.tiles_apart(centre, centre + 15 * cols), 15)
        # A row's last tile and the next row's first are far apart on the map.
        self.assertGreater(bayonet.tiles_apart(81 * cols - 1, 81 * cols), 2)

    def test_only_the_placed_pair_in_place_on_both_clients_is_chosen(self):
        placement = {"actor": (2, 3), "grid": 6291, "enemy": (263, 10), "enemy_grid": 6611}
        merc, enemy, other = _actor(2, 3, 12, 9, 6291), _actor(263, 10, 0, 0, 6611), _actor(5, 6, 12, 9, 6290)
        states = [{"actors": [merc, enemy, other]}, {"actors": [merc, enemy, other]}]
        candidates = [(1, (5, 6), (263, 10)), (0, (2, 3), (263, 10))]
        with mock.patch.object(bayonet, "_candidate_pairs", return_value=candidates):
            self.assertEqual(bayonet.placed_pair(states, placement), (0, (2, 3), (263, 10)))
            moved = dict(merc, grid=6292)
            behind = [states[0], {"actors": [moved, enemy, other]}]
            self.assertIsNone(bayonet.placed_pair(behind, placement))
        with mock.patch.object(bayonet, "_candidate_pairs", return_value=candidates[:1]):
            self.assertIsNone(bayonet.placed_pair(states, placement))

    def test_the_stock_numbers(self):
        self.assertEqual((bayonet.SINGLE, bayonet.BAYONET), (0, 9))
        self.assertEqual((bayonet.REJECTED, bayonet.APPLIED, bayonet.GAMEPLAY_REJECTED), (2, 3, 12))


if __name__ == "__main__":
    unittest.main()
