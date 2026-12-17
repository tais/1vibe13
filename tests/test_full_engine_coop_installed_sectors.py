"""Sector probe helpers: which sectors, and the line the test host writes about each."""
import contextlib
import io
import unittest

import full_engine_coop_installed_sectors as sectors


class Sectors(unittest.TestCase):
    def test_every_sector_but_the_palace(self):
        every = sectors.all_sectors()
        self.assertEqual(len(every), 16 * 16 - 1)
        self.assertNotIn(sectors.PALACE, every)
        self.assertEqual(sectors.name_of(sectors.PALACE), "P3")
        self.assertEqual([sectors.name_of(where) for where in (every[0], every[16], every[-1])], ["A1", "B1", "P16"])

    def test_a_list_and_going_on_behind_one(self):
        self.assertEqual(sectors.parse_arguments(["--sectors", "D13 I10"]).sectors, [[13, 4], [10, 9]])
        self.assertEqual(sectors.parse_arguments(["--after", "P14"]).sectors, [[15, 16], [16, 16]])
        for wrong in (["--sectors", "Q1"], ["--after", "P16"], ["--after", "P3"], ["--timeout-seconds", "0"], ["--ambushes"]):
            with self.subTest(wrong=wrong), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                sectors.parse_arguments(wrong)

    def test_scenes_come_only_when_asked_for(self):
        self.assertFalse(sectors.parse_arguments(["--sectors", "D13"]).scenes)
        self.assertTrue(sectors.parse_arguments(["--sectors", "D13", "--scenes"]).scenes)

    def test_battles_are_fought_or_stopped_in_only_when_asked_for(self):
        plain = sectors.parse_arguments(["--sectors", "H13"])
        self.assertEqual((plain.fight, plain.stop_in_battle, plain.garrison, plain.battle_seconds),
                         (False, False, sectors.GARRISON, 3600))
        fought = sectors.parse_arguments(["--sectors", "H13 I13", "--fight", "--garrison", "12", "--battle-seconds", "600"])
        self.assertEqual((fought.fight, fought.garrison, fought.battle_seconds), (True, 12, 600))
        self.assertTrue(sectors.parse_arguments(["--sectors", "H13", "--stop-in-battle"]).stop_in_battle)
        for wrong in (["--fight"], ["--stop-in-battle"], ["--sectors", "H13 I13", "--stop-in-battle"],
                      ["--sectors", "H13", "--stop-in-battle", "--fight"], ["--sectors", "H13", "--garrison", "0"],
                      ["--sectors", "H13", "--garrison", "33"], ["--sectors", "H13", "--battle-seconds", "30"]):
            with self.subTest(wrong=wrong), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                sectors.parse_arguments(wrong)

    def test_what_the_test_host_says_about_a_visit(self):
        line = "[co-op entry test] visit 7: sector=13,4 map=D13.DAT exists=1 enemies=8 decision=1"
        self.assertEqual(sectors.VISIT.search(line).groups(), ("7", "13", "4", "D13.DAT", "1", "8", "1"))


if __name__ == "__main__":
    unittest.main()
