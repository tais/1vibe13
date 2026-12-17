"""Quitting probe helpers: the options."""
import contextlib
import io
import unittest

import full_engine_coop_installed_quitting as quitting


class Quitting(unittest.TestCase):
    def test_every_reason_runs_unless_asked_otherwise(self):
        self.assertEqual(quitting.parse_arguments([]).reasons, [3, 1, 2])
        self.assertEqual(quitting.parse_arguments(["--reasons", "2"]).reasons, [2])
        self.assertFalse(quitting.parse_arguments([]).in_sector)

    def test_unknown_reasons_and_timeouts_are_refused(self):
        for wrong in (["--reasons", "4"], ["--reasons", ""], ["--reasons", "1,1,2,3"], ["--reasons", "pay"],
                      ["--timeout-seconds", "0"], ["--timeout-seconds", "901"]):
            with self.subTest(wrong=wrong), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                quitting.parse_arguments(wrong)

    def test_the_limits_cover_every_reason(self):
        self.assertEqual(set(quitting.NAMES), set(quitting.WITHIN))


if __name__ == "__main__":
    unittest.main()
