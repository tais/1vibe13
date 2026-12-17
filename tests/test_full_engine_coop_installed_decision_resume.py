"""Decision resume probe helpers: what counts as the same decision."""
import unittest
from unittest.mock import patch

import full_engine_coop_installed_decision_resume as probe


def snapshot(decision=1, inc=31, involved=4, world_seconds=123480):
    arrival = {"decision": decision, "kind": 3, "stage": 2, "x": 11, "y": 2, "z": 0, "involved": involved}
    group = {"slot": 30, "inc": inc, "x": 11, "y": 2, "between": False, "members": [1] * involved}
    return {"campaign": [{"phase": 2, "arrival": arrival, "world_seconds": world_seconds}] * 2,
            "groups": [{"groups": [group]}] * 2}


class SameDecision(unittest.TestCase):
    def test_new_numbers_of_a_new_process_do_not_count(self):
        self.assertEqual(probe.decision_of(snapshot()), probe.decision_of(snapshot(decision=7, inc=99)))

    def test_anything_the_players_see_counts(self):
        for changed in (snapshot(involved=3), snapshot(world_seconds=123481)):
            self.assertNotEqual(probe.decision_of(snapshot()), probe.decision_of(changed))

    def test_panels_are_compared_without_their_frame_count(self):
        class Leg:
            probes, guard, timeout = ["a", "b"], None, 1

        def seen(enemies, frames):
            with patch.object(probe, "wait_shared", return_value=snapshot()), \
                    patch.object(probe, "battle_panel", return_value={"frames": frames, "enemies": enemies}):
                return probe.look(Leg())[1]
        self.assertEqual(seen("7", 3), seen("7", 12))
        self.assertNotEqual(seen("7", 3), seen("?", 3))


class Trip(unittest.TestCase):
    def test_the_trip_ends_at_its_first_battle(self):
        with self.assertRaises(probe.BattleAhead):
            probe.StoppingLeg.enter_battle(object(), {"decision": 1}, 0)


if __name__ == "__main__":
    unittest.main()
