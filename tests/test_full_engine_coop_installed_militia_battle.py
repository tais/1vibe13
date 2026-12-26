"""Militia battle probe helpers."""
import contextlib
import io
import unittest

import full_engine_coop_installed_militia_battle as militia


LINE = ("[dedicated] militia battle autoresolved: sector=9,2; outcome=held; militia=12; militia_lost=0; "
        "enemies=10; enemies_killed=10; battle_seconds=13; sector_lost=0; mercs=0; mercs_killed=0")


class MilitiaBattleProbeTests(unittest.TestCase):
    def test_parses_the_server_summary(self):
        self.assertEqual(militia.parse_resolution("noise\n" + LINE + "\n"),
                         {"x": 9, "y": 2, "held": True, "captured": False, "militia": 12, "militia_lost": 0, "enemies": 10,
                          "enemies_killed": 10, "battle_seconds": 13, "sector_lost": False, "mercs": 0, "mercs_killed": 0})
        self.assertIsNone(militia.parse_resolution("[dedicated] something else"))

    def test_expected_notice_matches_the_outcome(self):
        held = militia.parse_resolution(LINE)
        self.assertEqual(militia.expected_notice(held)["outcome"], militia.MILITIA_HELD)
        lost = dict(held, held=False, militia_lost=300, sector_lost=True)
        notice = militia.expected_notice(lost)
        self.assertEqual((notice["outcome"], notice["militia_lost"], notice["z"], notice["sector_control_lost"]),
                         (militia.MILITIA_DEFEATED, 255, 0, False))
        self.assertTrue(militia.expected_notice(lost, important=True)["sector_control_lost"])

    def test_an_army_comes_whole(self):
        lost = militia.parse_resolution(LINE.replace("outcome=held", "outcome=defeated").replace("militia=12; militia_lost=0", "militia=1; militia_lost=1")
                                        .replace("sector_lost=0", "sector_lost=1").replace("enemies=10; enemies_killed=10", "enemies=107; enemies_killed=0"))
        militia.check_resolution(lost, "army")
        self.assertEqual(militia.expected_notice(lost)["outcome"], militia.MILITIA_DEFEATED)
        with self.assertRaisesRegex(militia.SmokeFailure, "not the whole army"):
            militia.check_resolution(dict(lost, enemies=64), "army")

    def test_control_changes(self):
        text = ("[co-op entry test] militia target enemy-controlled=0; message-box=0; clock=1\n"
                "[co-op entry test] militia target enemy-controlled=1; message-box=0; clock=9\n")
        self.assertEqual(militia.control_changes(text), [(False, False), (True, False)])

    def test_leader_index_requires_one_leader(self):
        self.assertEqual(militia.leader_index([{"local_leader": False}, {"local_leader": True}]), 1)
        with self.assertRaises(militia.SmokeFailure):
            militia.leader_index([{"local_leader": True}, {"local_leader": True}])

    def test_a_stop_with_the_box_open_closes_it_and_saves(self):
        log = "\n".join(militia.STOP_MARKERS)
        self.assertTrue(militia.stop_sequence_ok(log))
        self.assertFalse(militia.stop_sequence_ok(log + militia.STOP_FAILED))
        self.assertFalse(militia.stop_sequence_ok("\n".join(militia.STOP_MARKERS[:2])))
        self.assertTrue(militia.parse_arguments(["--outcome", "town-taken", "--stop-at-notice"]).stop_at_notice)
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            militia.parse_arguments(["--stop-at-notice"])

    def test_a_scene_goes_with_the_lost_town_only(self):
        self.assertTrue(militia.parse_arguments(["--outcome", "town-taken", "--with-scene"]).with_scene)
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            militia.parse_arguments(["--with-scene"])

    def test_the_box_tells_a_militia_battle_or_a_lost_sector(self):
        view = {"x": 9, "y": 1, "outcome": militia.SECTOR_LOST, "militia_lost": 0, "enemies_killed": 0,
                "sector_control_lost": True}
        town = "Enemy forces have just taken over Omerta."
        self.assertTrue(town.startswith(militia.notice_text(view)) and militia.told_in_full(view, town))
        held = {**view, "y": 2, "militia_lost": 3, "enemies_killed": 4, "outcome": militia.MILITIA_HELD,
                "sector_control_lost": False}
        text = "Enemy forces have just been spotted in B9. The militia held: 3 militia lost, 4 enemies killed."
        self.assertTrue(text.startswith(militia.notice_text(held)) and militia.told_in_full(held, text))
        self.assertFalse(militia.told_in_full(held, f"{text} {town}"))
        lost = {**held, "outcome": militia.MILITIA_DEFEATED, "sector_control_lost": True}
        text = "Enemy forces have just invaded Drassen. The militia were defeated: 3 militia lost, 4 enemies killed."
        self.assertTrue(text.startswith(militia.notice_text(lost)) and militia.told_in_full(lost, f"{text} {town}"))
        self.assertFalse(militia.told_in_full(lost, text))

    def test_unconscious_mercs_die_are_taken_or_stay(self):
        line = LINE.replace("outcome=held", "outcome=captured").replace("mercs=0", "mercs=2")
        taken = militia.parse_resolution(line)
        self.assertEqual(militia.expected_notice(taken)["outcome"], militia.MERCS_CAPTURED)
        self.assertEqual(militia.expected_notice(dict(taken, captured=False))["outcome"], militia.MERCS_KILLED)
        self.assertEqual(militia.expected_notice(dict(taken, held=True))["outcome"], militia.MILITIA_HELD)
        seen = "".join(f"[co-op entry test] unconscious merc {slot}:1: life={life}; dead=0; prisoner={prisoner}; sector=9,2; minute=1\n"
                       for slot, life, prisoner in ((2, 10, 0), (3, 10, 0), (2, 35, 1), (3, 35, 1)))
        mercs = militia.merc_states(seen)
        self.assertEqual(mercs, {(2, 1): (35, False, True, (9, 2)), (3, 1): (35, False, True, (9, 2))})
        militia.check_mercs(taken, mercs, "mercs-captured")
        with self.assertRaises(militia.SmokeFailure):
            militia.check_mercs(dict(taken, mercs=1), mercs, "mercs-captured")
        killed = dict(taken, captured=False, mercs=1, mercs_killed=1)
        militia.check_mercs(killed, {(2, 1): (0, True, False, (9, 2))}, "mercs-killed")
        with self.assertRaises(militia.SmokeFailure):
            militia.check_mercs(killed, {(2, 1): (10, False, False, (9, 2))}, "mercs-killed")
        militia.check_mercs(killed, {(2, 1): (0, True, False, (9, 2))}, "mercs-arrive")
        with self.assertRaises(militia.SmokeFailure):
            militia.check_mercs(dict(killed, mercs_killed=0), {(2, 1): (10, False, False, (9, 2))}, "mercs-arrive")

    def test_the_box_tells_the_fate_of_unconscious_mercs(self):
        view = {"x": 9, "y": 2, "outcome": militia.MERCS_KILLED, "militia_lost": 0, "enemies_killed": 0, "sector_control_lost": False}
        self.assertEqual(militia.notice_text(view), "Enemies attack your mercs in sector B9")
        attack = "Enemies attack your mercs in sector B9: Forest! None of your mercs are able to fight!"
        self.assertTrue(militia.told_in_full(view, f"{attack} They were killed."))
        taken = dict(view, outcome=militia.MERCS_CAPTURED, sector_control_lost=True)
        self.assertTrue(militia.told_in_full(taken, f"{attack} They were captured. The mine in Drassen has been taken over."))
        self.assertFalse(militia.told_in_full(taken, f"{attack} They were captured."))


if __name__ == "__main__":
    unittest.main()
