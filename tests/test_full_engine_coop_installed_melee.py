"""Melee probe helpers."""
from pathlib import Path
import unittest

import full_engine_coop_installed_melee as melee

ROOT = Path(__file__).resolve().parents[1]
RUNTIME = ROOT / "Ja2" / "DedicatedCoopRuntime.cpp"
TRACKER = ROOT / "Ja2" / "DedicatedCoopAttack.cpp"
ENTRY = ROOT / "tests" / "full_engine_coop_installed_entry.cpp"


class MeleeProbeTests(unittest.TestCase):
    LOG = ("[co-op entry test] melee placed: actor=1:2; target=263:10; grid=6451; target-grid=6611; hand=37; "
           "action-grid=6451; sees=1\n")
    FAR = ("[co-op entry test] melee walk-up search: sites=96; tried=3; moved=3; unseen=2; unreachable=0; "
           "beside=0; unaffordable=0; ms=1\n"
           "[co-op entry test] melee placed: actor=0:1; target=263:10; grid=6133; target-grid=6611; hand=37; "
           "action-grid=6451; sees=1; cost=49; ap=100\n")

    def test_placement_is_read_for_the_right_merc(self):
        placed = melee.placement(self.LOG, (1, 2))
        self.assertEqual(placed["target"], (263, 10))
        self.assertEqual((placed["grid"], placed["action_grid"], placed["hand"], placed["sees"]), (6451, 6451, 37, True))
        self.assertIsNone(placed["cost"])
        self.assertIsNone(melee.placement(self.LOG, (0, 1)))
        self.assertIsNone(melee.placement("[co-op entry test] melee placement refused: actor=1:2; x", (1, 2)))

    def test_a_walk_up_placement_carries_the_cursor_cost(self):
        placed = melee.placement(self.FAR, (0, 1))
        self.assertEqual((placed["grid"], placed["action_grid"], placed["target_grid"]), (6133, 6451, 6611))
        self.assertEqual((placed["cost"], placed["ap"]), (49, 100))

    def test_target_life_reports_a_killed_enemy_as_gone(self):
        alive = {"actors": [{"slot": 263, "inc": 10, "life": 29, "pose": True}]}
        self.assertEqual(melee.target_life([alive, alive], (263, 10)), 29)
        self.assertEqual(melee.target_life([{"actors": []}, {"actors": []}], (263, 10)), "gone")
        self.assertIsNone(melee.target_life([alive, {"actors": []}], (263, 10)))

    def test_walk_endings_are_read_in_order(self):
        text = ("[dedicated] melee walk-up ended (stopped)\nnoise\n"
                "[dedicated] melee walk-up ended (merc down)\n")
        self.assertEqual(melee.walk_endings(text), ["stopped", "merc down"])
        self.assertEqual(melee.walk_endings(""), [])

    def test_tiles_touch_only_as_neighbours(self):
        columns = 160
        self.assertTrue(melee.adjacent(columns, 6451, 6611))      # straight south
        self.assertTrue(melee.adjacent(columns, 6450, 6611))      # diagonal
        self.assertFalse(melee.adjacent(columns, 6133, 6611))     # three rows away
        self.assertFalse(melee.adjacent(columns, 6611, 6611))     # the same tile
        self.assertFalse(melee.adjacent(columns, 6559, 6560))     # a row's last and the next row's first

    def test_the_newest_receipt_names_the_command(self):
        self.assertEqual(melee.last_command({"receipt": None}), 0)
        self.assertEqual(melee.last_command({"receipt": {"command": 7, "status": 3}}), 7)

    def test_the_server_and_host_print_the_lines_the_probe_reads(self):
        runtime = RUNTIME.read_text(encoding="utf-8")
        self.assertIn('"[dedicated] melee walk-up ended (%s)\\n"', runtime)
        tracker = TRACKER.read_text(encoding="utf-8")
        for why in ("merc gone", "merc down", "cancelled", "stopped", "stalled"):
            self.assertIn(f'"{why}"', tracker)
        entry = ENTRY.read_text(encoding="utf-8")
        self.assertIn('"action-grid=%d; sees=%d; cost=%d; ap=%d\\n"', entry)
        self.assertIn('"[co-op entry test] melee walk-up search: sites=%zu; tried=%zu; moved=%u; unseen=%u; "', entry)

    def test_walk_up_is_a_flag(self):
        self.assertFalse(melee.parse_arguments(["--fixture-executable", "a", "--client-executable", "b"]).walk_up)
        self.assertTrue(melee.parse_arguments(["--fixture-executable", "a", "--client-executable", "b",
                                               "--walk-up"]).walk_up)


if __name__ == "__main__":
    unittest.main()
