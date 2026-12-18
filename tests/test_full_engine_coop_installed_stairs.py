"""Stairs probe helpers: which sectors, the stairs down, and what the test host says."""
import contextlib
import io
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest

import full_engine_coop_installed_stairs as stairs
from full_engine_coop_installed_exit_grid import EXIT_MARKER, WORLD_MARKER


class Stairs(unittest.TestCase):
    def test_the_palace_comes_last(self):
        self.assertEqual(stairs.parse_arguments([]).sectors, [[9, 10], [4, 11], stairs.PALACE])
        self.assertEqual(stairs.parse_arguments(["--sectors", "K4 J9"]).sectors, [[4, 11], [9, 10]])
        for wrong in (["--sectors", "P3 J9"], ["--sectors", "A9"], ["--sectors", " "], ["--timeout-seconds", "0"],
                      ["--resume-below", "--lose-below"], ["--fight-below"], ["--fight-below", "--resume-below",
                      "--sectors", "J9"], ["--fight-below", "--sectors", "J9", "--battle-seconds", "30"]):
            with self.subTest(wrong=wrong), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                stairs.parse_arguments(wrong)

    def test_fighting_below_is_for_tixa_and_orta(self):
        args = stairs.parse_arguments(["--fight-below", "--sectors", "J9 K4"])
        self.assertTrue(args.fight_below)
        self.assertEqual(args.sectors, [[9, 10], [4, 11]])
        self.assertFalse(stairs.parse_arguments([]).fight_below)

    def test_the_stairs_down_from_the_loaded_sector(self):
        with tempfile.TemporaryDirectory() as folder:
            log = Path(folder) / "server.log"
            log.write_text(f"{WORLD_MARKER}2 sector=9,10,0 exits=3\n" + "".join(
                f"{EXIT_MARKER}{source} destination={destination} grid=6315\n"
                for source, destination in ((9334, "9,10,1"), (9335, "9,10,1"), (100, "10,10,0"))), encoding="utf-8")
            server = SimpleNamespace(log_path=log)
            self.assertEqual(stairs.stairs_to(server, [9, 10, 0], [9, 10, 1]), [9334, 9335])
            self.assertEqual(stairs.stairs_to(server, [9, 10, 0], [9, 10, 2]), [])
            self.assertEqual(stairs.stairs_to(server, [9, 10, 1], [9, 10, 0]), [])

    def test_what_the_test_host_says(self):
        said = stairs.SCENARIO.search("[co-op entry test] scenario 7: queen-flees profile=75 here=1 level=1")
        self.assertEqual((said[1], said[2]), ("7", "queen-flees profile=75 here=1 level=1"))


if __name__ == "__main__":
    unittest.main()
