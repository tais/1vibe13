"""Unit tests for the installed creature attack probe."""
import contextlib
import io
import unittest

from full_engine_coop_installed_creatures import INFESTED, TOLD, parse_arguments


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
        said = {"militia": "Creatures attacked D13: Drassen Mine. The militia beat them off.",
                "squad": "Creatures attacked D13: Drassen Mine. Your mercs beat them off.",
                "nobody": "Creatures attack and kill 5 civilians in sector D13: Drassen Mine."}
        self.assertEqual(set(TOLD), set(said))
        for who, wanted in TOLD.items():
            self.assertEqual([other for other, line in said.items() if wanted.search(line)], [who])


if __name__ == "__main__":
    unittest.main()
