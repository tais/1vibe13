"""Own-sector probe helpers: the options and the test host's count of the enemies."""
import contextlib
import io
import unittest

import full_engine_coop_installed_own_sector as own

LINE = ("[co-op entry test] hostiles {}: sector={} total={} garrison=0/{}/0 robots=0 jeeps=0 tanks=0 creatures=0{}\n")
GROUP = "; group {} team=1 size=10 between=0 from=0,0 to=0,0 army=0/5/5 robots=0 jeeps=0 tanks=0 fighting=0/0/0/0/0/0 intention=0"


class OwnSector(unittest.TestCase):
    def test_the_timeout_is_bounded(self):
        self.assertEqual(own.parse_arguments(["--timeout-seconds", "60"]).timeout_seconds, 60)
        for wrong in ("0", "901"):
            with self.subTest(wrong=wrong), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                own.parse_arguments(["--timeout-seconds", wrong])

    def test_the_last_count_in_the_squads_sector(self):
        text = (LINE.format("on entry", "9,1", 4, 4, "") + LINE.format("beset", "9,1", 26, 6, GROUP.format(3) + GROUP.format(4)) +
                LINE.format("on entry", "9,1", 26, 6, GROUP.format(3) + GROUP.format(4)) + LINE.format("on entry", "9,2", 1, 1, ""))
        self.assertEqual(own.hostiles(text, "beset"), (26, 6, 2))
        self.assertEqual(own.hostiles(text, "on entry"), (26, 6, 2))
        self.assertEqual(own.hostiles(LINE.format("after the seeded win", "9,1", 0, 0, ""), "after the seeded win"), (0, 0, 0))
        self.assertIsNone(own.hostiles(text, "on the map"))


if __name__ == "__main__":
    unittest.main()
