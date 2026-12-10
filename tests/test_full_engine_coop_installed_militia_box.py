"""Militia box probe helpers: the fixture's seed lines and stock's texts."""
import unittest

import full_engine_coop_installed_militia_box as militia


class MilitiaBoxProbeTests(unittest.TestCase):
    def test_both_seed_lines_are_parsed_exactly(self):
        drassen = ("[co-op entry test] drassen seeded: group=30; leader=0:1; loyalty=100; "
                   "volunteers=999999; balance=19140\n")
        box = ("[co-op entry test] militia box seeded: leaderless=2:1; unagreed=10; assignment=0; charged=0; "
               "fee=750; refused=6; refused_assignment=0\n")
        self.assertEqual(militia.parse_seed("x\n" + drassen + box),
                         {"leader": [0, 1], "balance": 19140, "leaderless": [2, 1], "unagreed": 10,
                          "assignment": 0, "charged": 0, "fee": 750, "refused": 6, "refused_assignment": 0})
        # Both lines, or no seed.
        self.assertIsNone(militia.parse_seed(drassen))
        self.assertIsNone(militia.parse_seed(box))

    def test_stock_texts(self):
        # New113HAMMessage[6] and pMilitiaConfirmStrings[0]/[1] around the fee.
        self.assertEqual(militia.leadership_text("Ivan"), "Ivan lacks sufficient Leadership score to train militia.")
        self.assertEqual(militia.fee_text(750), "Training a squad of town militia will cost $750. Approve expenditure?")

    def test_codes_match_the_server_and_the_model(self):
        # DedicatedCoopAssignmentCode::Refused is the sixth code, FeeNotAgreed the tenth; the
        # model's militia messages follow the squad box's (9..17).
        self.assertEqual((militia.REFUSED, militia.FEE_NOT_AGREED, militia.TRAIN_MILITIA), (6, 10, 6))
        self.assertEqual((militia.MILITIA_LEADERSHIP, militia.MILITIA_FEE), (12, 16))


if __name__ == "__main__":
    unittest.main()
