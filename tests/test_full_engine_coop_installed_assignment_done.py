"""Assignment-done probe helpers."""
import unittest

import full_engine_coop_installed_assignment_done as done


class AssignmentDoneProbeTests(unittest.TestCase):
    def test_the_seed_line_is_parsed_exactly(self):
        seed = done.parse_seed("x\n[co-op entry test] repair seeded: actor=0:1; gun=5; status=85; toolkit=6\n")
        self.assertEqual(seed, {"actor": [0, 1], "gun": 5, "status": 85, "toolkit": 6})
        self.assertIsNone(done.parse_seed("[co-op entry test] repair seeded: actor=0:1"))

    def test_only_the_skipped_box_counts_as_the_update(self):
        self.assertIsNone(done.parse_update("[dedicated] militia training session finished in (13,4)"))
        update = done.parse_update("[dedicated] assignment update (reason 2): Kaboom, Fox; time compression "
                                   "stopped, no pause lock\n")
        self.assertEqual(update, {"reason": 2, "names": "Kaboom, Fox"})


if __name__ == "__main__":
    unittest.main()
