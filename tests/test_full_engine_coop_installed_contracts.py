"""Contract probe helpers: stock's contract menu shading, the action address and replicated roster lookup."""
import unittest

import full_engine_coop_installed_contracts as contracts


class ContractProbeTests(unittest.TestCase):
    def test_menu_lines_follow_stock(self):
        c = contracts
        self.assertEqual([c.FUNDS, c.SPACE, c.ONE_DAY, c.ONE_WEEK, c.TWO_WEEKS, c.DISMISS, c.CANCEL], list(range(7)))

    def test_shading_follows_stock(self):
        c = contracts
        aim = {"aim": True, "life": 80, "salary": [1000, 6000, 11000]}
        extensions = (1 << c.ONE_DAY) | (1 << c.ONE_WEEK) | (1 << c.TWO_WEEKS)
        self.assertEqual(c.shaded_lines(aim, 100000), 0)
        self.assertEqual(c.shaded_lines(aim, 6000), 1 << c.TWO_WEEKS)
        self.assertEqual(c.shaded_lines(aim, 999), extensions)
        # Stock compares the day's price unsigned: in debt the day stays unshaded.
        self.assertEqual(c.shaded_lines(aim, -5), (1 << c.ONE_WEEK) | (1 << c.TWO_WEEKS))
        self.assertEqual(c.shaded_lines(dict(aim, aim=False), 100000), extensions)
        self.assertEqual(c.shaded_lines(dict(aim, life=c.OKLIFE - 1), 100000), extensions)
        self.assertEqual(c.shaded_lines(dict(aim, life=c.OKLIFE), 100000), 0)

    def test_nobody_decides_about_the_dead_or_the_captured(self):
        merc = {"contract_end_minutes": 600, "pending_hire": False, "assignment": 0}
        roster = [dict(merc, actor=[3, 4]), dict(merc, actor=[1, 2], assignment=contracts.ASSIGNMENT_DEAD),
                  dict(merc, actor=[2, 3], assignment=contracts.ASSIGNMENT_POW), dict(merc, actor=[4, 5], pending_hire=True),
                  dict(merc, actor=[5, 6], contract_end_minutes=0), dict(merc, actor=[0, 1])]
        self.assertEqual(contracts.due_contracts(roster, 599), [])
        self.assertEqual(contracts.due_contracts(roster, 600), [[0, 1], [3, 4]])

    def test_actions_address_a_merc_by_slot_and_incarnation(self):
        self.assertEqual(contracts.packed([3, 11]), 3 | (11 << 16))

    def test_choices_prove_a_week_then_a_dismissal(self):
        c = contracts

        def made(choice, outcome=c.APPLIED):
            return {"choice": choice, "receipt": {"outcome": outcome}}

        self.assertEqual(c.next_choice([]), c.ONE_WEEK)
        self.assertEqual(c.next_choice([made(c.ONE_WEEK)]), c.DISMISS)
        self.assertEqual(c.next_choice([made(c.ONE_WEEK), made(c.DISMISS)]), c.ONE_DAY)
        # A merc stock's WillMercRenew lets go is dismissed: the next merc is
        # offered the week, and the dismissal already happened.
        refused = [made(c.ONE_WEEK, c.NATIVE_REJECTED), made(c.DISMISS)]
        self.assertEqual(c.next_choice(refused), c.ONE_WEEK)
        self.assertEqual(c.next_choice(refused + [made(c.ONE_WEEK)]), c.ONE_DAY)

    def test_balance_changes_match_the_menus(self):
        c = contracts

        def made(choice, price, change, outcome=c.APPLIED):
            return {"actor": [0, 1], "choice": choice, "receipt": {"outcome": outcome}, "menu": {"price": price},
                    "change": change}

        week, day = made(c.ONE_WEEK, 1950, -1950), made(c.ONE_DAY, 340, -340)
        self.assertEqual(c.balance_changes([week, day]), (2290, 0))
        # Stock refunds a dismissed merc's medical deposit.
        self.assertEqual(c.balance_changes([week, made(c.DISMISS, 0, 1500), day]), (2290, 1500))
        self.assertEqual(c.balance_changes([made(c.ONE_WEEK, 1950, 0, c.NATIVE_REJECTED)]), (0, 0))
        for wrong in (made(c.ONE_WEEK, 1950, -1949), made(c.ONE_DAY, 340, 0), made(c.DISMISS, 0, -1),
                      made(c.ONE_WEEK, 1950, -1950, c.NATIVE_REJECTED)):
            with self.assertRaises(c.SmokeFailure):
                c.balance_changes([wrong])

    def test_roster_row_finds_the_exact_actor(self):
        economy = {"roster": [{"actor": [0, 1], "contract_end_minutes": 10}, {"actor": [1, 2], "contract_end_minutes": 20}]}
        self.assertEqual(contracts.roster_row(economy, (1, 2))["contract_end_minutes"], 20)
        self.assertIsNone(contracts.roster_row(economy, [2, 3]))


if __name__ == "__main__":
    unittest.main()
