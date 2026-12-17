"""NPC dialogue probe helpers: stock talk radius, tile choice and fixture parsing."""
import unittest
from unittest import mock

import full_engine_coop_installed_npc_dialogue as dialogue


class Managed:
    def __init__(self, lines):
        self.lines = lines


def state(actors, columns=10, rows=10):
    return {"columns": columns, "rows": rows, "actors": actors}


def actor(grid, level=0, life=50):
    return {"grid": grid, "level": level, "life": life}


class NpcDialogueTests(unittest.TestCase):
    def test_pyth_spaces_matches_stock_integer_distance(self):
        self.assertEqual(dialogue.pyth_spaces(0, 0, 10), 0)
        self.assertEqual(dialogue.pyth_spaces(0, 3, 10), 3)
        self.assertEqual(dialogue.pyth_spaces(0, 33, 10), 4)  # sqrt(18) -> 4
        self.assertEqual(dialogue.pyth_spaces(55, 44, 10), 1)

    def test_talk_tiles_prefer_adjacent_free_in_range_tiles(self):
        npc, merc, bystander = actor(55), actor(11), actor(56)
        tiles = dialogue.talk_tiles(state([npc, merc, bystander]), merc, npc)
        self.assertNotIn(55, tiles)
        self.assertNotIn(56, tiles, "occupied tiles are never chosen")
        self.assertTrue(all(dialogue.pyth_spaces(tile, 55, 10) < dialogue.TALK_RADIUS for tile in tiles))
        self.assertEqual(tiles[0], 45, "adjacent to the NPC first, then nearest to the merc")
        self.assertTrue(all(abs(tile // 10 - 5) <= 1 and abs(tile % 10 - 5) <= 1 for tile in tiles[:7]))

    def test_talk_tiles_stay_inside_the_map(self):
        npc = actor(0)
        tiles = dialogue.talk_tiles(state([npc]), actor(99), npc)
        self.assertTrue(tiles and all(0 <= tile < 100 and tile % 10 <= 2 for tile in tiles))

    def test_ring_tiles_stand_just_beyond_the_talk_radius_back_toward_the_origin(self):
        # 20 x 20 map: the NPC in the middle, the merc beside it, a bystander on the ring.
        npc, merc, bystander = actor(210), actor(211), actor(205)
        world = dict(state([npc, merc, bystander]), columns=20, rows=20)
        tiles = dialogue.ring_tiles(world, merc, npc, toward=0)
        self.assertTrue(tiles)
        self.assertNotIn(205, tiles, "occupied tiles are never chosen")
        distances = [dialogue.pyth_spaces(tile, 210, 20) for tile in tiles]
        self.assertTrue(all(5 <= distance <= 7 for distance in distances), "beyond the talk radius, within seven")
        self.assertEqual(distances, sorted(distances), "just beyond the radius first")
        nearest = [tile for tile, distance in zip(tiles, distances) if distance == 5]
        squared = [(tile // 20) ** 2 + (tile % 20) ** 2 for tile in nearest]
        self.assertEqual(squared, sorted(squared), "then back toward where the merc came from")
        edge = dict(world, rows=12)
        self.assertTrue(all(0 <= tile < 240 for tile in dialogue.ring_tiles(edge, merc, npc)))

    def test_fixture_npc_position_uses_the_latest_line(self):
        server = Managed([
            "[co-op entry test] npc profile=101 grid=11291 level=0",
            "[co-op entry test] npc profile=114 grid=11289 level=0",
            "[co-op entry test] npc profile=101 grid=11300 level=1",
        ])
        with mock.patch.object(dialogue, "log_text", lambda managed: "\n".join(managed.lines)):
            self.assertEqual(dialogue.fixture_npc_position(server, 101), {"grid": 11300, "level": 1})
            self.assertEqual(dialogue.fixture_npc_position(server, 114), {"grid": 11289, "level": 0})
            self.assertIsNone(dialogue.fixture_npc_position(server, 57))

    def test_fixture_fact_reads_the_latest_line(self):
        server = Managed(["[co-op entry test] facts 13=0 23=0", "[co-op entry test] facts 13=1 23=1"])
        with mock.patch.object(dialogue, "log_text", lambda managed: "\n".join(managed.lines)):
            self.assertTrue(dialogue.fixture_fact(server, 23))
            self.assertFalse(dialogue.fixture_fact(server, 99))
        with mock.patch.object(dialogue, "log_text", lambda managed: ""):
            self.assertIsNone(dialogue.fixture_fact(server, 23))

    def test_npc_lead_parses_the_latest_state(self):
        server = Managed(["[co-op entry test] npc-lead 101 grid=7482 record=30 action=2 every-frame=1 closest=9072 distance=24",
                          "[co-op entry test] npc-lead 101 grid=7482 record=32 action=5 every-frame=0 closest=7481 distance=1"])
        with mock.patch.object(dialogue, "log_text", lambda managed: "\n".join(managed.lines)):
            self.assertEqual(dialogue.npc_lead(server, 101)["action"], dialogue.TRAVERSE_EAST)
            self.assertIsNone(dialogue.npc_lead(server, 57))

    def test_quote_text_decodes_utf16_units(self):
        self.assertEqual(dialogue.quote_text({"quote": [34, 87, 104, 121, 34]}), '"Why"')

    def test_approaches_click_stock_rows_and_done(self):
        rows = [{"word": word, "box": [102, 14 + 16 * index, 197, 26 + 16 * index], "enabled": True}
                for index, word in enumerate(dialogue.STOCK_WORDS)]
        panel = {"rows": rows, "done": {"word": "Done", "box": [112, 114, 192, 134], "enabled": True}}
        self.assertEqual(dialogue.panel_control(panel, 1)["word"], "Friendly")
        self.assertEqual(dialogue.panel_control(panel, 5)["word"], "Come Again?")
        self.assertEqual(dialogue.panel_control(panel, 4)["word"], "Recruit", "Recruit is row 5; row 4 is Give")
        self.assertEqual(dialogue.panel_control(panel, 0)["word"], "Done")
        self.assertNotIn(28, dialogue.APPROACH_ROWS, "no approach clicks Give")
        self.assertEqual(dialogue.panel_point(panel, 1), (149, 36))
        self.assertEqual(dialogue.panel_point(panel, 0), (152, 124))

    def test_panel_point_stays_inside_an_inclusive_region(self):
        for box in ([0, 0, 0, 0], [5, 7, 6, 8], [102, 14, 197, 26]):
            x, y = dialogue.centre(box)
            self.assertTrue(box[0] <= x <= box[2] and box[1] <= y <= box[3])

    def test_panel_seen_summarizes_only_a_drawn_panel(self):
        self.assertIsNone(dialogue.panel_seen({"panel": {"shown": False}}))
        self.assertIsNone(dialogue.panel_seen({}))
        self.assertEqual(dialogue.panel_seen({"panel": {"shown": True, "name": "Fatima", "face": "FACES\\b101.sti",
                                                        "shaded": False}}), ["Fatima", "FACES\\b101.sti", False])


if __name__ == "__main__":
    unittest.main()
