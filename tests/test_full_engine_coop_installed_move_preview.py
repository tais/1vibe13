"""Move-preview probe helpers."""
from pathlib import Path
import re
import unittest
from unittest import mock

import full_engine_coop_installed_move_preview as move_preview
from full_engine_coop_installed_cursor import RUN, TARGET, WALK
from full_engine_coop_installed_process_smoke import SmokeFailure

DECORATION = Path(__file__).resolve().parents[1] / "Ja2" / "FullEngineCoopClientCursorDecoration.h"


def cursor(kind=WALK, value=16, invalid=False, flash_ms=0, color=208, centred=False, point=(16, 14), drawn=True,
           box=(17, 20, 35, 35), bar=False):
    return {"kind": "cursor", "cursor": kind, "decoration": {
        "box": list(box) if box else None,
        "number": {"shown": True, "value": value, "invalid": invalid, "flash_ms": flash_ms, "color": color,
                   "centred": centred, "point": list(point), "drawn": drawn, "at": [10, 12]},
        "bar": {"shown": bar, "option": True, "chance": 0, "value": 0, "drawn": bar, "left": 0, "top": 0,
                "interior": 33, "fill": 0}}}


class MovePreviewProbeTests(unittest.TestCase):
    def test_flash_constants_follow_the_decoration_header(self):
        text = DECORATION.read_text(encoding="utf-8")

        def constant(name):
            return int(re.search(rf"{name} = (\d+);", text).group(1))

        self.assertEqual((move_preview.WHITE, move_preview.DARK),
                         (constant("FullEngineCoopClientCursorNumberWhite"),
                          constant("FullEngineCoopClientCursorNumberDark")))
        self.assertEqual(move_preview.FLASH_WHITE_MS, constant("FullEngineCoopClientCursorFlashWhiteMs"))
        self.assertEqual(move_preview.FLASH_CYCLE_MS, constant("FullEngineCoopClientCursorFlashWhiteMs") +
                         constant("FullEngineCoopClientCursorFlashDarkMs"))
        self.assertEqual(move_preview.MOVE_NUMBER_POINT, [constant("FullEngineCoopClientMoveNumberX"),
                                                          constant("FullEngineCoopClientMoveNumberY")])

    def test_the_flash_colour_follows_stocks_cycle(self):
        for flash_ms, colour in ((0, 208), (149, 208), (150, 141), (649, 141), (650, 208), (799, 208),
                                 (800, 141)):
            self.assertEqual(move_preview.flash_color(flash_ms), colour, flash_ms)

    def test_a_number_counts_only_when_composed_and_drawn(self):
        self.assertEqual(move_preview.shown_number(cursor())["value"], 16)
        self.assertIsNone(move_preview.shown_number(cursor(drawn=False)))
        hidden = cursor()
        hidden["decoration"]["number"]["shown"] = False
        self.assertIsNone(move_preview.shown_number(hidden))
        self.assertIsNone(move_preview.shown_number({"kind": "cursor", "cursor": WALK}))
        self.assertIsNone(move_preview.shown_number(None))

    def test_the_move_number_is_checked_as_stock_draws_it(self):
        affordable = {"ap": 16, "available": 22}
        self.assertEqual(move_preview.check_move_number(cursor(), affordable)["value"], 16)
        self.assertEqual(move_preview.check_move_number(cursor(kind=RUN), affordable)["value"], 16)
        unaffordable = {"ap": 30, "available": 22}
        self.assertTrue(move_preview.check_move_number(
            cursor(value=30, invalid=True, flash_ms=700, color=208), unaffordable)["invalid"])
        self.assertTrue(move_preview.check_move_number(
            cursor(value=30, invalid=True, flash_ms=200, color=141), unaffordable)["invalid"])
        for broken, preview in ((cursor(kind=TARGET), affordable), (cursor(value=15), affordable),
                                (cursor(invalid=True), affordable), (cursor(centred=True), affordable),
                                (cursor(point=(17, 17)), affordable), (cursor(box=(17, 17, 35, 35)), affordable),
                                (cursor(box=None), affordable), (cursor(color=141), affordable),
                                (cursor(bar=True), affordable),
                                (cursor(value=30, invalid=True, flash_ms=200, color=208), unaffordable),
                                (cursor(value=30, invalid=False), unaffordable), (cursor(drawn=False), affordable)):
            with self.assertRaises(SmokeFailure, msg=str(broken)):
                move_preview.check_move_number(broken, preview)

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

    def test_tab_selects_a_merc_with_his_weapon_lowered(self):
        class Probe:
            def __init__(self):
                self.sent, self.selected = [], (1, 2)

            def send(self, operation):
                self.sent.append(operation)
                self.selected = (0, 1) if self.selected == (1, 2) else (1, 2)
                return len(self.sent)

            def receive(self, request, kinds, deadline, guard):
                return {"kind": "select_next_input", "queued": True}

        probe = Probe()
        animations = {(1, 2): 136, (0, 1): move_preview.STANDING}

        def states(probes, deadline, guard):
            return [{"actors": [{"slot": slot, "inc": inc, "pose": True, "animation": animation, "grid": 7,
                                 "ap": 90} for (slot, inc), animation in animations.items()]}]

        with mock.patch.object(move_preview, "_states", states), \
                mock.patch.object(move_preview, "cursor_reply", lambda p, g, d: {"selected": list(p.selected)}), \
                mock.patch.object(move_preview, "wait_selected",
                                  lambda p, g, d, wanted: tuple(p.selected) if wanted(tuple(p.selected)) else None):
            merc, actor = move_preview.select_lowered(probe, [probe], None, 1e12)
        self.assertEqual((merc, actor["animation"]), ((0, 1), move_preview.STANDING))
        self.assertEqual(probe.sent, ["SELECT_NEXT_INPUT"])
        animations[(0, 1)] = 136
        with mock.patch.object(move_preview, "_states", states), \
                mock.patch.object(move_preview, "cursor_reply", lambda p, g, d: {"selected": list(p.selected)}), \
                mock.patch.object(move_preview, "wait_selected", lambda p, g, d, wanted: tuple(p.selected)):
            with self.assertRaises(SmokeFailure):
                move_preview.select_lowered(Probe(), [None], None, 1e12)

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
