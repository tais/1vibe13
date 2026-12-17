"""Shared assignment probe helpers: replicated member lookup, and the O key's
assignment mode gone from the module with the key (S2f)."""
import unittest

import full_engine_coop_installed_assignments as assignments


class AssignmentProbeTests(unittest.TestCase):
    def test_member_assignment_finds_the_exact_actor(self):
        reply = {"groups": [{"slot": 3, "inc": 4, "members": [{"slot": 0, "inc": 1, "profile": 239, "assignment": 0}]},
                            {"slot": 5, "inc": 9, "members": [{"slot": 1, "inc": 2, "profile": 238, "assignment": 47}]}]}
        self.assertEqual(assignments.member_assignment(reply, [1, 2]), ([5, 9], 47))
        self.assertEqual(assignments.member_assignment(reply, (0, 1)), ([3, 4], 0))
        self.assertEqual(assignments.member_assignment(reply, [1, 3]), (None, None))

    def test_no_key_driven_assignment_remains(self):
        # Every order goes through stock's assignment menu (order_by_menu).
        for name in ("assign", "assign_once", "order_for", "order_for_once", "keys_for", "KEY_ASSIGN", "main"):
            self.assertFalse(hasattr(assignments, name), name)


if __name__ == "__main__":
    unittest.main()
