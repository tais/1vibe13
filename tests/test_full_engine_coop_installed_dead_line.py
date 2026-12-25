import contextlib
import io
import unittest
from unittest import mock

import full_engine_coop_installed_dead_line as dead


class DeadLineTests(unittest.TestCase):
    def test_arguments(self):
        self.assertEqual(dead.parse_arguments(["--return", "wait"]).way, "wait")
        for wrong in ([], ["--return", "never"], ["--return", "wait", "--timeout-seconds", "0"]):
            with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
                dead.parse_arguments(wrong)

    def test_the_late_order_comes_before_the_game_notices(self):
        self.assertLess(dead.LATE_ORDER, 120)
        self.assertGreater(dead.RETURN_LIMIT, 120)

    def test_an_order_belongs_to_one_player(self):
        self.assertEqual(dead.owned({"assigned": [[3, 1], [1, 2]]}), [(1, 2), (3, 1)])
        with mock.patch.object(dead, "apply_one_move", return_value={"owner": 0}) as one:
            self.assertEqual(dead.move(["a", "b"], None, ["sa", "sb"], 1, 5), {"owner": 0})
            one.assert_called_once_with(["b"], None, ["sb"], 5)
            one.return_value = None
            with self.assertRaisesRegex(dead.SmokeFailure, "player 2"):
                dead.move(["a", "b"], None, ["sa", "sb"], 1, 5)


if __name__ == "__main__":
    unittest.main()
