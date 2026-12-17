"""What the single-player run must have shown."""
import unittest

import installed_single_player as single
from full_engine_coop_installed_process_smoke import SmokeFailure

PLAYED = ["hired 4", "landed: mercs 4 enemies 5", "quick save", "quick load", "loaded: as it was saved",
          "won: turns 6 shots 12 mercs 4"]


def log(lines):
    return "noise\n" + "".join(f"[single player] {index:4} s  {line}\n" for index, line in enumerate(lines))


class SinglePlayerRunTests(unittest.TestCase):
    def test_a_whole_game(self):
        self.assertEqual(single.check(log(PLAYED))["won"], ("6", "12", "4"))

    def test_a_missing_step_fails(self):
        for step in (0, 1, 2, 4, 5):
            with self.subTest(step=PLAYED[step]), self.assertRaises(SmokeFailure):
                single.check(log(PLAYED[:step] + PLAYED[step + 1:]))

    def test_a_wrong_step_fails(self):
        for step, line in ((0, "hired 3"), (4, "loaded: DIFFERENT")):
            with self.subTest(line=line), self.assertRaises(SmokeFailure):
                single.check(log(PLAYED[:step] + [line] + PLAYED[step + 1:]))


if __name__ == "__main__":
    unittest.main()
