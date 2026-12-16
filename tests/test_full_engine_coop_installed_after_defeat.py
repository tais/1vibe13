"""After-defeat probe helpers."""
import unittest

import full_engine_coop_installed_after_defeat as after


def quote(profile, week, status=1):
    return {"profile": profile, "status": status, "total": [0, 0, week]}


def merc(slot, **changes):
    row = {"actor": [slot, slot + 10], "pending_hire": False, "sector": [9, 1, 0], "group": [30, 31], "between": False}
    row.update(changes)
    return row


def decision(**changes):
    value = {"decision": 1, "kind": after.BATTLE_DECISION, "x": 9, "y": 1, "z": 0, "involved": 2}
    value.update(changes)
    return value


class AfterDefeatProbeTests(unittest.TestCase):
    def test_hires_the_cheapest_who_comes_and_can_be_paid(self):
        quotes = [quote(1, 900), quote(2, 300, status=4), quote(3, 500)]
        self.assertEqual(after.cheapest(quotes, 1000), 3)
        self.assertIsNone(after.cheapest(quotes, 400))
        self.assertIsNone(after.cheapest([quote(2, 300, status=4)], 1000))

    def test_a_merc_on_the_way_has_not_landed(self):
        economy = {"roster": [merc(4), merc(5, pending_hire=True), merc(6)]}
        self.assertEqual([row["actor"] for row in after.landed(economy, [[4, 14], [5, 15]])], [[4, 14]])

    def test_a_whole_flight_in_a_squad_in_a9(self):
        actors = [[4, 14], [5, 15]]
        self.assertEqual(after.landing_problem([merc(4), merc(5)], actors, decision()), "")

    def test_what_is_wrong_with_a_landing(self):
        actors = [[4, 14], [5, 15]]
        both = [merc(4), merc(5)]
        self.assertIn("not the battle", after.landing_problem(both, actors, decision(kind=1)))
        self.assertIn("not the battle", after.landing_problem(both, actors, decision(x=10)))
        self.assertIn("1 of 2", after.landing_problem(both[:1], actors, decision()))
        self.assertIn("not in a squad", after.landing_problem([merc(4), merc(5, group=[0, 0])], actors, decision()))
        self.assertIn("counts 1", after.landing_problem(both, actors, decision(involved=1)))

    def test_argument_bounds(self):
        for arguments in (["--timeout-seconds", "0"], ["--hires", "0"], ["--hires", "7"], ["--answer", "wait"]):
            with self.assertRaises(SystemExit):
                after.parse_arguments(arguments)


if __name__ == "__main__":
    unittest.main()
