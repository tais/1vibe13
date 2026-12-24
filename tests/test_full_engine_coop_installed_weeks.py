"""Unit tests for the installed weeks probe."""
import contextlib
import io
import unittest

from full_engine_coop_installed_weeks import COUNTRY, counts, parse_arguments


class WeeksProbeTests(unittest.TestCase):
    def test_arguments(self):
        args = parse_arguments([])
        self.assertEqual((args.days, args.militia), (21, 12))
        self.assertEqual(parse_arguments(["--days", "2", "--militia", "0"]).militia, 0)
        for wrong in (["--days", "0"], ["--days", "91"], ["--militia", "21"], ["--timeout-seconds", "0"],
                      ["--budget-seconds", "59"]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                parse_arguments(wrong)

    def test_the_hosts_line(self):
        line = "[co-op entry test] scenario 3: country sectors=28 refused=0 militia=12 lair=2"
        self.assertEqual(COUNTRY.search(line).groups(), ("3", "28", "0", "12", "2"))

    def test_what_is_counted(self):
        log = "\n".join((
            "[dedicated] creatures beaten off: sector=13,4; creatures=5; by=militia",
            "[dedicated] militia battle autoresolved: sector=9,1; outcome=held; militia=12; militia_lost=1",
            "[dedicated] militia battle autoresolved: sector=9,2; outcome=defeated; militia=12; militia_lost=12",
            "[dedicated] native prompt answered OK (map notice): Creatures attack and kill 5 civilians in sector H8: Cambria."))
        self.assertEqual(counts(log), {"creatures beaten off": 1, "attacks on militia": 2, "of those lost": 1,
                                       "attacks on civilians": 1})


if __name__ == "__main__":
    unittest.main()
