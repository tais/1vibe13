"""Hover probe helpers."""
import unittest

import full_engine_coop_installed_hover as hover


class HoverProbeTests(unittest.TestCase):
    def test_the_target_is_clear_of_other_mercs_and_on_the_map_view(self):
        boxes = {(1, 2): [388, 192, 412, 244], (2, 3): [388, 212, 412, 264], (3, 4): [500, 100, 524, 152]}
        # (1, 2)'s centre (400, 218) lies in (2, 3)'s body, and vice versa.
        self.assertEqual(hover.pick_target(boxes, 1366, 648), (3, 4))
        self.assertIsNone(hover.pick_target({(3, 4): [500, 700, 524, 752]}, 1366, 648))
        self.assertIsNone(hover.pick_target({}, 1366, 648))

    def test_names_decode_the_replicated_units(self):
        self.assertEqual(hover.text([75, 97, 98, 111, 111, 109]), "Kaboom")
        self.assertEqual(hover.centre([388, 192, 412, 244]), (400, 218))
        self.assertTrue(hover.inside((400, 218), [388, 192, 412, 244]))
        self.assertFalse(hover.inside((412, 218), [388, 192, 412, 244]))


if __name__ == "__main__":
    unittest.main()
