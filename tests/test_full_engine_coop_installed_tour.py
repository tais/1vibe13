"""Tour probe helpers: the route, the contracts and the slots people take."""
import contextlib
import io
import unittest

import full_engine_coop_installed_contracts as contracts
import full_engine_coop_installed_tour as tour


def people(*pairs):
    return "\n".join(f"[co-op entry test] people slots={slots} named={named} ours=4 enemies=7 creatures=0 militia=0 civilians=0"
                     for slots, named in pairs)


class Route(unittest.TestCase):
    def test_sectors_are_named_as_on_the_map(self):
        self.assertEqual(tour.sector("D13"), [13, 4])
        self.assertEqual(tour.parse_arguments(["--route", "D15 N3"]).route, [[15, 4], [3, 14]])
        self.assertEqual(len(tour.parse_arguments([]).route), len(tour.ROUTE.split()))
        for name in ("D17", "Q1", "d13", ""):
            with self.subTest(name=name), self.assertRaises(ValueError):
                tour.sector(name)
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            tour.parse_arguments(["--route", "D15 X9"])

    def test_the_squad_has_room_for_two_more(self):
        self.assertEqual([tour.parse_arguments(line).hire for line in ([], ["--hire", "2"])], [0, 2])
        for wrong in ("3", "-1"):
            with self.subTest(wrong=wrong), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                tour.parse_arguments(["--hire", wrong])

    def test_the_doctor_comes_only_when_asked(self):
        self.assertEqual([tour.parse_arguments(line).doctor for line in ([], ["--doctor"])], [False, True])
        self.assertEqual(tour.DOCTOR.findall("[co-op entry test] doctor 1: treated=3\n[co-op entry test] doctor 2: treated=0\n"), ["3", "0"])


class Contracts(unittest.TestCase):
    def test_a_week_if_there_is_money_else_a_day_else_goodbye(self):
        member = {"salary": [500, 3000]}
        self.assertEqual([tour.renewal(member, balance) for balance in (3000, 2999, 499)],
                         [contracts.ONE_WEEK, contracts.ONE_DAY, contracts.DISMISS])


class Slots(unittest.TestCase):
    def test_a_sector_uses_no_more_slots_than_the_fullest_one_had_people(self):
        self.assertEqual(tour.slot_problem(people((6, 6), (11, 11), (29, 29), (29, 12))), "")
        self.assertEqual(tour.slot_problem(people((14, 14), (34, 30))), "")     # C5 takes some of its people away again
        self.assertIn("34 slots", tour.slot_problem(people((6, 6), (17, 11), (34, 17))))
        self.assertTrue(tour.slot_problem("nothing"))

    def test_every_held_slot_names_a_living_person(self):
        def held(*rows):
            return "\n".join(f"[co-op entry test] people slots={slots} held={kept} named={named} ours=4 enemies=5 creatures=0 "
                             f"militia=0 civilians=7" for slots, kept, named in rows)
        self.assertEqual(tour.slot_problem(held((6, 6, 6), (29, 16, 16))), "")    # Cambria's loading takes 13 away again
        self.assertIn("13 slot(s) are held by people who are gone", tour.slot_problem(held((6, 6, 6), (29, 29, 16))))
        self.assertIn("reaches slot 201", tour.slot_problem(held((201, 40, 40))))


if __name__ == "__main__":
    unittest.main()
