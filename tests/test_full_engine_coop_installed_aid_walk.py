"""First-aid walk-up probe helpers."""
import unittest

import full_engine_coop_installed_aid_walk as aid_walk


def actor(slot, grid, life=60, team=0, level=0, hostile=False, active=True, in_sector=True):
    return {"slot": slot, "inc": 1, "grid": grid, "life": life, "team": team, "level": level,
            "hostile": hostile, "active": active, "in_sector": in_sector}


class AidWalkProbeTests(unittest.TestCase):
    def test_beside_is_a_straight_neighbour_only(self):
        self.assertTrue(aid_walk.beside(1001, 1002, 160))
        self.assertTrue(aid_walk.beside(1001, 1161, 160))
        self.assertFalse(aid_walk.beside(1001, 1162, 160), "a diagonal neighbour is no first-aid tile")
        self.assertFalse(aid_walk.beside(1001, 1003, 160))
        self.assertFalse(aid_walk.beside(159, 160, 160), "neighbours across a row edge are not beside")
        self.assertFalse(aid_walk.beside(1001, 1001, 160))

    def test_the_nearest_pair_not_beside_each_other_is_chosen(self):
        state = {"columns": 160, "assigned": [[1, 1], [2, 1]],
                 "actors": [actor(1, 1001), actor(2, 1002), actor(3, 1004), actor(4, 1162)]}
        self.assertEqual(aid_walk.choose_pair(state), ((1, 1), (4, 1)),
                         "the diagonal teammate is one step away; the straight neighbour is skipped")

    def test_only_healthy_teammates_on_the_medic_level_qualify(self):
        state = {"columns": 160, "assigned": [[1, 1]],
                 "actors": [actor(1, 1001), actor(2, 1003, life=30), actor(3, 1003, level=1),
                            actor(4, 1003, team=1), actor(5, 1003, hostile=True), actor(6, 1003, in_sector=False)]}
        self.assertIsNone(aid_walk.choose_pair(state))
        state["actors"].append(actor(7, 1005))
        self.assertEqual(aid_walk.choose_pair(state), ((1, 1), (7, 1)))

    def test_the_medic_is_one_of_the_owner_mercs(self):
        state = {"columns": 160, "assigned": [[9, 1]], "actors": [actor(1, 1001), actor(2, 1005)]}
        self.assertIsNone(aid_walk.choose_pair(state), "the owner has no merc in the sector")

    def test_the_seed_is_read_for_the_right_pair(self):
        text = ("[co-op entry test] aid seeded: medic=1:1; patient=4:1; medic-grid=1001; patient-grid=1162; "
                "distance=1; health=45; bleeding=15; kit=201; begin=26; look=4\n")
        self.assertEqual(aid_walk.seeded(text, (1, 1), (4, 1)),
                         {"medic_grid": 1001, "patient_grid": 1162, "distance": 1, "health": 45, "bleeding": 15,
                          "kit": 201, "begin": 26, "look": 4})
        self.assertIsNone(aid_walk.seeded(text, (4, 1), (1, 1)))

    def test_bystanders_are_healthy_teammates_on_the_medic_level(self):
        def merc(slot, life=60, bleeding=0, **rest):
            value = actor(slot, 1000 + slot, life=life, **rest)
            value["bleeding"] = bleeding
            return value
        state = {"actors": [merc(1), merc(4, bleeding=5), merc(2), merc(3, life=10), merc(5, level=1),
                            merc(6, team=1), merc(7, hostile=True), merc(8, in_sector=False), merc(9, life=80)]}
        self.assertEqual(aid_walk.choose_bystander(state, (1, 1), (4, 1)), [(2, 1), (9, 1)])

    def test_the_refusal_line_is_stock_s_for_life(self):
        self.assertEqual(aid_walk.refusal_line("Ivan", 80, 80), "Ivan doesn't need first aid.")
        self.assertEqual(aid_walk.refusal_line("Ivan", 60, 80),
                         "Ivan does not need immediate first aid or bandaging but rather more serious medical "
                         "attention and/or rest.")

    def test_the_aid_number_is_the_begin_the_walk_and_one_turn_or_none(self):
        self.assertTrue(aid_walk.aid_number_is_stock(50, 24, 26, 4))
        self.assertTrue(aid_walk.aid_number_is_stock(54, 24, 26, 4))
        self.assertFalse(aid_walk.aid_number_is_stock(52, 24, 26, 4), "half a turn is no turn")
        self.assertFalse(aid_walk.aid_number_is_stock(26, 24, 26, 4), "the walk is part of the number")
        self.assertFalse(aid_walk.aid_number_is_stock(24, 24, 26, 4), "so is the begin")

    def test_the_click_lands_where_the_patient_is_frontmost(self):
        patient = {"box": [691, 76, 715, 128], "foot": [703, 124]}
        self.assertEqual(aid_walk.frontmost_point(patient, []), (703, 102), "a free patient is clicked mid-body")
        behind = {"box": [671, 66, 695, 118], "foot": [683, 114]}
        self.assertEqual(aid_walk.frontmost_point(patient, [behind]), (703, 102),
                         "a merc behind the patient never takes the hover")
        # The run that showed it: Bull a tile in front covers the patient's middle.
        front = {"box": [691, 96, 715, 148], "foot": [703, 144]}
        point = aid_walk.frontmost_point(patient, [front])
        self.assertIsNotNone(point)
        self.assertTrue(691 <= point[0] < 715 and 76 <= point[1] < 96, f"above the merc in front: {point}")
        level = {"box": [691, 86, 715, 138], "foot": [703, 124]}
        point = aid_walk.frontmost_point(patient, [level])
        self.assertTrue(point is not None and point[1] < 86, f"a tie on the feet is no win: {point}")
        cover = {"box": [680, 60, 730, 150], "foot": [705, 146]}
        self.assertIsNone(aid_walk.frontmost_point(patient, [cover]), "a patient covered everywhere has no point")

    def test_the_aid_view_needs_both_clients_to_agree(self):
        def state(medic_grid, providing):
            return {"actors": [
                {"slot": 1, "inc": 1, "pose": True, "grid": medic_grid, "bleeding": 0, "hand_medical_kit_points": 90,
                 "medical_service": {"providing": providing, "patient_slot": 4, "patient_inc": 1}},
                {"slot": 4, "inc": 1, "pose": True, "grid": 1162, "bleeding": 15, "hand_medical_kit_points": 0,
                 "medical_service": {}}]}
        treating = state(1161, True)
        self.assertEqual(aid_walk.aid_view([treating, treating], (1, 1), (4, 1)), (1161, 1162, 15, 90, True))
        self.assertIsNone(aid_walk.aid_view([treating, state(1001, False)], (1, 1), (4, 1)))
        self.assertFalse(aid_walk.providing_to({"medical_service": {"providing": True, "patient_slot": 2,
                                                                     "patient_inc": 1}}, (4, 1)))


if __name__ == "__main__":
    unittest.main()
