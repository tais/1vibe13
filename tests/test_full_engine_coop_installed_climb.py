"""Climb probe helpers."""
import unittest

import full_engine_coop_installed_climb as climb


class ClimbProbeTests(unittest.TestCase):
    def test_climb_site_is_read_for_the_right_merc(self):
        text = ("[co-op entry test] climb site: actor=1:2; grid=6300\n"
                "[co-op entry test] climb site: actor=0:1; grid=6301\n")
        self.assertEqual(climb.climb_site(text, (0, 1)), 6301)
        self.assertEqual(climb.climb_site(text, (1, 2)), 6300)
        self.assertIsNone(climb.climb_site(text, (2, 3)))
        self.assertIsNone(climb.climb_site("[co-op entry test] climb site refused: actor=0:1", (0, 1)))

    def test_shared_place_needs_both_clients_to_agree(self):
        state = lambda grid, level: {"actors": [{"slot": 1, "inc": 2, "grid": grid, "level": level, "pose": True}]}
        self.assertEqual(climb.shared_place([state(6460, 1), state(6460, 1)], (1, 2)), (6460, 1))
        self.assertIsNone(climb.shared_place([state(6460, 1), state(6300, 0)], (1, 2)))

    def test_the_roof_walk_starts_two_tiles_away_and_never_with_the_own_tile(self):
        steps = climb.steps_around()
        self.assertEqual(len(steps), 48)
        self.assertNotIn((0, 0), steps)
        self.assertTrue(all(max(map(abs, step)) == 2 for step in steps[:16]))

    def test_the_head_is_high_on_the_body_and_inside_it(self):
        self.assertEqual(climb.head_point([100, 200, 140, 280]), (120, 210))
        self.assertEqual(climb.head_point([0, 0, 2, 4]), (1, 2))

    def test_a_head_behind_somebody_is_not_clicked(self):
        behind, front, aside = [691, 76, 715, 128], [691, 60, 715, 148], [800, 76, 824, 128]
        boxes = {(1, 2): behind, (3, 4): front, (5, 6): aside}
        self.assertEqual(climb.clickable_by_the_head(boxes), [(3, 4), (5, 6)])
        self.assertEqual(climb.clickable_by_the_head({(1, 2): [691, 76, 715, 128], (3, 4): [691, 96, 715, 148]}),
                         [(1, 2), (3, 4)])


if __name__ == "__main__":
    unittest.main()
