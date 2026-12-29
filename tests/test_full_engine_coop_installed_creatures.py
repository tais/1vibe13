"""Unit tests for the installed creature attack probe."""
import contextlib
import io
import unittest

from full_engine_coop_installed_creatures import INFESTED, TOLD, SmokeFailure, check_the_battle, parse_arguments

ATTACKED = "[dedicated] creatures attack: sector=13,4; number=5; encounter=3; by={}\n"
CLOSED = ("[dedicated] autoresolve closed: id=4; sector=13,4; outcome={}; mercs={}; mercs_killed=0; militia={}; "
          "militia_lost=1; enemies=5; enemies_killed=5; battle_seconds=80; sector_lost=0\n")


class CreatureProbeTests(unittest.TestCase):
    def test_who_is_in_the_town(self):
        self.assertEqual(parse_arguments([]).who, "militia")
        for who in ("militia", "nobody", "squad", "loaded"):
            self.assertEqual(parse_arguments(["--who", who]).who, who)
        self.assertFalse(parse_arguments([]).strong)
        for wrong in (["--who", "bloodcats"], ["--timeout-seconds", "0"], ["--timeout-seconds", "901"]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                parse_arguments(wrong)

    def test_the_hosts_line(self):
        line = "[co-op entry test] scenario 2: infest lair=1 militia=12 at=1865"
        self.assertEqual(INFESTED.search(line).groups(), ("2", "1", "12", "1865"))
        self.assertIsNone(INFESTED.search("[co-op entry test] scenario 2: shades"))

    def test_what_the_players_read(self):
        self.assertEqual(set(TOLD), {"nobody"})
        self.assertTrue(TOLD["nobody"].search("Creatures attack and kill 5 civilians in sector D13: Drassen Mine."))
        self.assertIsNone(TOLD["nobody"].search("Creatures attack and kill 5 civilians in sector D14: Drassen."))

    def test_the_battle_fits_who_was_there(self):
        self.assertTrue(check_the_battle("militia", ATTACKED.format("autoresolve") + CLOSED.format("won", 0, 12)))
        self.assertFalse(check_the_battle("squad", ATTACKED.format("the players") + CLOSED.format("lost or left", 2, 0)))
        for who, said in (("militia", ATTACKED.format("autoresolve")), ("squad", CLOSED.format("won", 2, 0)),
                          ("squad", ATTACKED.format("the players") + CLOSED.format("won", 0, 12)),
                          ("militia", ATTACKED.format("autoresolve") + CLOSED.format("won", 2, 12)),
                          ("militia", ATTACKED.format("autoresolve").replace("number=5", "number=4") + CLOSED.format("won", 0, 12))):
            with self.assertRaises(SmokeFailure):
                check_the_battle(who, said)


if __name__ == "__main__":
    unittest.main()
