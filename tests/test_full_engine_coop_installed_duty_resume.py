"""Duty resume probe helpers."""
import unittest

import full_engine_coop_installed_duty_resume as resume

LINE = ("[dedicated] resumed paused on the map: mercs=4; in a squad=3; ready=0; travelling=3; on the way in=0; dead=0; "
        "captured=0; other=0\n")


class DutyResumeProbeTests(unittest.TestCase):
    def test_the_servers_counts(self):
        self.assertEqual(resume.resumed_counts("x\n" + LINE), resume.expected_counts(4, 1))
        self.assertNotEqual(resume.resumed_counts(LINE), resume.expected_counts(4, 4))
        self.assertIsNone(resume.resumed_counts("[dedicated] starter campaign state rejected: ineligible\n"))

    def test_nobody_travels_when_everybody_is_on_duty(self):
        self.assertEqual(resume.expected_counts(4, 4)["travelling"], 0)

    def test_the_squad_that_travels(self):
        groups = [{"slot": 30, "inc": 31, "members": [{"slot": 0}, {"slot": 1}]}, {"slot": 80, "inc": 86, "members": [{"slot": 3}]}]
        self.assertEqual(resume.squad_without(groups, [[3, 4]]), [30, 31])
        self.assertIsNone(resume.squad_without(groups, []))
        self.assertIsNone(resume.squad_without(groups, [[0, 1], [3, 4]]))

    def test_arguments(self):
        self.assertTrue(resume.parse_arguments(["--everybody"]).everybody)
        with self.assertRaises(SystemExit):
            resume.parse_arguments(["--timeout-seconds", "0"])


if __name__ == "__main__":
    unittest.main()
