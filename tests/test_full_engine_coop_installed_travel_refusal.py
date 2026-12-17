"""Travel refusal probe helpers."""
import unittest

import full_engine_coop_installed_travel_refusal as refusal


def receipt(**changes):
    value = {"action": 1, "outcome": 6, "native_detail": 0x8000 | (3 << 8) | 33}
    value.update(changes)
    return value


class TravelRefusalProbeTests(unittest.TestCase):
    def test_reads_the_sentence_and_the_member(self):
        self.assertEqual(refusal.refusal_of(receipt()), (33, 3))
        self.assertEqual(refusal.refusal_of(receipt(native_detail=0x8000)), (0, 0))

    def test_other_answers_carry_no_sentence(self):
        for changes in ({"action": 2}, {"outcome": 1}, {"outcome": 8}, {"native_detail": 1}, {"native_detail": 0}):
            self.assertIsNone(refusal.refusal_of(receipt(**changes)), changes)

    def test_the_hurt_merc_marker(self):
        found = refusal.HURT_MARKER.search("[co-op entry test] hurt merc seeded: actor=3:7; life=10; squad=4")
        self.assertEqual([int(value) for value in found.groups()], [3, 7, 10, 4])

    def test_timeout_bounds(self):
        with self.assertRaises(SystemExit):
            refusal.parse_arguments(["--timeout-seconds", "0"])


if __name__ == "__main__":
    unittest.main()
