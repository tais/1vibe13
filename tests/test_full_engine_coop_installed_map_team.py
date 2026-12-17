"""Strategic-map team list probe helpers."""
from pathlib import Path
import re
import unittest

import full_engine_coop_installed_map_team as probe

ROOT = Path(__file__).resolve().parents[1]


def define(path, name):
    text = (ROOT / path).read_text(encoding="utf-8")
    return int(re.search(rf"#define\s+{name}\s+(\d+)", text).group(1))


def member(slot, name, sector=(9, 1, 0), assignment=0):
    return {"actor": [slot, 1], "name": name, "sector": list(sector), "assignment": assignment}


class MapTeamProbeTests(unittest.TestCase):
    MEMBERS = [member(1, "Ira"), member(2, "Dimitri"), member(3, "Barry"), member(4, "Fox"), member(5, "Ivan")]

    def test_the_rebuild_is_the_slot_order_sorted_by_name(self):
        # The list model's unit test: Barry, Dimitri, Fox, Ira, Ivan.
        self.assertEqual(probe.rebuilt(self.MEMBERS), [[3, 1], [2, 1], [4, 1], [1, 1], [5, 1]])

    def test_the_ported_sorts_match_the_models_cases(self):
        order = probe.rebuilt(self.MEMBERS)
        self.assertEqual(probe.stock_sort(order, self.MEMBERS, probe.NAME, True),
                         [[5, 1], [1, 1], [4, 1], [2, 1], [3, 1]])
        self.assertEqual(probe.stock_sort(order, self.MEMBERS, probe.ID, False),
                         [[1, 1], [2, 1], [3, 1], [4, 1], [5, 1]])
        self.assertEqual(probe.stock_sort(order, self.MEMBERS, probe.ID, True),
                         [[5, 1], [4, 1], [3, 1], [2, 1], [1, 1]])
        with self.assertRaises(ValueError):
            probe.stock_sort(order, self.MEMBERS, probe.LOCATION, False)

    def test_equal_names_follow_stocks_exchange_order(self):
        # Stock's exchange loop is not stable: Al trades places with the first Ann, and the
        # first Ann then lands behind the second.
        twins = [member(1, "Ann"), member(2, "Ann"), member(3, "Al")]
        self.assertEqual(probe.stock_sort([[2, 1], [1, 1], [3, 1]], twins, probe.NAME, False),
                         [[3, 1], [1, 1], [2, 1]])

    def test_the_constants_are_the_games(self):
        colours = "Utils/Font Control.h"
        self.assertEqual(define(colours, "FONT_WHITE"), probe.FONT_WHITE)
        self.assertEqual(define(colours, "FONT_YELLOW"), probe.FONT_YELLOW)
        self.assertEqual(define(colours, "FONT_LTBLUE"), probe.FONT_LTBLUE)
        self.assertEqual(define("Strategic/mapscreen.cpp", "FONT_MAP_DKYELLOW"), probe.FONT_DKYELLOW)
        panel = (ROOT / "Ja2/FullEngineCoopClientMapTeamPanel.cpp").read_text(encoding="utf-8")
        frames = re.search(r"SortFrames = \{([\d, ]+)\}", panel).group(1)
        self.assertEqual([int(value) for value in frames.split(",")], probe.SORT_FRAMES)
        self.assertIn(f"DarkYellow = {probe.FONT_DKYELLOW}, Elsewhere = {probe.ELSEWHERE}", panel)
        model = (ROOT / "Ja2/FullEngineCoopClientMapTeam.h").read_text(encoding="utf-8")
        self.assertIn(f"OnDuty = {probe.ON_DUTY}, Vehicle = {probe.VEHICLE},", model)
        self.assertIn("enum class Sort : std::uint8_t { Name, Assignment, Sleep, Location, Destination, Departure, Id };",
                      model)

    def test_cells_step_a_rows_pitch(self):
        team = {"cells": [[[4, 26, 52, 15], [60, 26, 52, 15]], [[4, 41, 52, 15], [60, 41, 52, 15]]]}
        self.assertEqual(probe.cell(team, probe.NAME_CELL, 3), [4, 71, 52, 15])
        self.assertEqual(probe.cell(team, probe.ASSIGNMENT_CELL, 0), [60, 26, 52, 15])

    def test_colours_and_squads(self):
        here = [9, 1, 0]
        self.assertEqual(probe.sector_colour(member(1, "A"), here), probe.FONT_YELLOW)
        self.assertEqual(probe.sector_colour(member(1, "A", assignment=probe.VEHICLE), here), probe.FONT_YELLOW)
        self.assertEqual(probe.sector_colour(member(1, "A", assignment=probe.ON_DUTY + 5), here), probe.FONT_DKYELLOW)
        self.assertEqual(probe.sector_colour(member(1, "A", sector=(10, 1, 0)), here), probe.ELSEWHERE)
        groups = {"groups": [{"slot": 3, "inc": 2, "members": [{"slot": 1, "inc": 1}, {"slot": 4, "inc": 1}]}]}
        self.assertEqual(probe.squad_of(groups, [4, 1]), ([3, 2], [[1, 1], [4, 1]]))
        self.assertEqual(probe.squad_of(groups, [2, 1]), (None, []))
        self.assertTrue(probe.overlaps([0, 0, 10, 10], [5, 5, 10, 10]))
        self.assertFalse(probe.overlaps([0, 0, 254, 600], [254, 0, 262, 596]))
        self.assertFalse(probe.overlaps([0, 106, 262, 254], [0, 0, 262, 106]))

    def test_the_negative_control_only_moves_the_name_click(self):
        self.assertTrue(probe.parse_arguments(["--miss-row"]).miss_row)
        self.assertFalse(probe.parse_arguments([]).miss_row)
        source = Path(probe.__file__).read_text(encoding="utf-8")
        self.assertIn("aim = cell(team, NAME_CELL, count) if args.miss_row else cell(team, NAME_CELL, name_row)", source)
        self.assertEqual(source.count("*middle(aim)"), 1)


if __name__ == "__main__":
    unittest.main()
