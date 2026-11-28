"""Unload probe helpers."""
import unittest

import full_engine_coop_installed_unload as unload


def view(slots, ground=()):
    return {"inventories": [{"actor": [1, 2], "slots": [{"slot": s, "item": i, "count": c} for s, i, c in slots],
                             "ground": {"items": [{"summary": {"item": item}} for item in ground]}}]}


class UnloadProbeTests(unittest.TestCase):
    def test_a_pocket_or_the_feet_must_gain_a_magazine(self):
        before = unload.magazines(view([(5, 11, 1), (25, 408, 1)]), (1, 2), 408)
        self.assertEqual(before, {"pocket 25": 1})
        self.assertEqual(unload.new_magazine(before, unload.magazines(view([(25, 408, 2)]), (1, 2), 408)), "pocket 25")
        self.assertEqual(unload.new_magazine(before, unload.magazines(view([(25, 408, 1)], [408]), (1, 2), 408)), "feet")
        self.assertIsNone(unload.new_magazine(before, unload.magazines(view([(25, 408, 1)]), (1, 2), 408)))


if __name__ == "__main__":
    unittest.main()
