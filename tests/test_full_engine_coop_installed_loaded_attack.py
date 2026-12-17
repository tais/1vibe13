"""Loaded-sector arrival probe helpers (walls 3/3n and a joining squad)."""
import contextlib
import io
import unittest

import full_engine_coop_installed_loaded_attack as attack
import full_engine_coop_installed_squad_joins as joins

SEEDED = ("[co-op entry test] loaded-sector attack seeded: mode={mode}; group=3; attackers=3; militia_b9={militia}; "
          "enemies_b9={enemies}; arrival=1862; minute=1860")
WAITED = ("[dedicated] battle arrival waits for the map: group={group}; team={team}; sector={sector}; world=9,1,0; minute={minute}")
ASKED = ("[dedicated] campaign arrival decision pending: id=1; kind={kind}; group=3:86; sector=9,1,0; time=111780; "
         "campaign paused; awaiting an explicit player decision")
CALLED = "[dedicated] militia reinforcements called: id=1; sector=9,1; militia_before=0; militia_after={after}; prepared=1"
IN_SECTOR = "Enemy in sector!"


def log(militia=6, enemies=0, group=3, team=1, sector="9,1,0", minute=1863, waits=1, returns=1, kind="battle", after=6,
        early="", late=IN_SECTOR):
    lines = [IN_SECTOR, SEEDED.format(mode="militia" if militia else "alone", militia=militia, enemies=enemies), early]
    lines += [WAITED.format(group=group, team=team, sector=sector, minute=minute)] * waits
    lines += [attack.MAP_RETURN_MARKER] * returns
    lines.append(ASKED.format(kind=kind))
    if after:
        lines.append(CALLED.format(after=after))
    return "\n".join(lines + [late]) + "\n"


class LoadedAttackProbeTests(unittest.TestCase):
    def test_arguments(self):
        self.assertEqual(attack.parse_arguments([]).neighbours, "militia")
        for module, argv in ((attack, ["--neighbours", "bloodcats"]), (attack, ["--timeout-seconds", "0"]),
                             (joins, ["--timeout-seconds", "901"])):
            with self.subTest(argv=argv), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                module.parse_arguments(argv)

    def test_the_attack_waits_once_and_becomes_one_battle(self):
        self.assertEqual(attack.log_problems("militia", log()), [])
        self.assertEqual(attack.log_problems("none", log(militia=0, after=0)), [])
        for change in ({"group": 4}, {"team": 0}, {"sector": "9,2,0"}, {"minute": 1864}, {"waits": 0}, {"waits": 2}, {"returns": 0},
                       {"returns": 2}, {"kind": "coordinate-attack"}, {"after": 0}, {"enemies": 7},
                       {"early": "[dedicated] secured sector contested; encounter resumed"},
                       {"early": "[dedicated] native dialog requires handling: screen=5; flags=4; text=Call reinforcements"}):
            with self.subTest(change=change):
                self.assertTrue(attack.log_problems("militia", log(**change)))
        self.assertTrue(attack.log_problems("none", log()))
        self.assertTrue(attack.log_problems("none", log(militia=0, after=6)))
        self.assertTrue(attack.log_problems("militia", ""))

    def test_soldiers_in_the_sector_are_wrong_only_before_the_map(self):
        self.assertEqual(attack.log_problems("militia", log(late=IN_SECTOR)), [])
        self.assertEqual(attack.log_problems("militia", log(early=IN_SECTOR)),
                         ["the soldiers stepped into the sector the players were still in"])

    def test_only_our_own_mercs_places_count(self):
        state = {"assigned": [[0, 1], [2, 3]], "actors": [{"slot": 0, "inc": 1, "grid": 10}, {"slot": 2, "inc": 3, "grid": 11},
                                                        {"slot": 2, "inc": 9, "grid": 12}, {"slot": 120, "inc": 5, "grid": 13}]}
        self.assertEqual(attack.our_grids(state), {"0:1": 10, "2:3": 11})


class SquadJoinsProbeTests(unittest.TestCase):
    MEMBERS = [[0, 1], [1, 2]]

    def state(self, grids=(10, 11), life=(70, 71), pose=True, ready=True):
        return {"ready": ready, "actors": [{"slot": slot, "inc": inc, "grid": grid, "life": health, "pose": pose}
                                           for (slot, inc), grid, health in zip(self.MEMBERS, grids, life)]}

    def test_both_clients_must_show_the_whole_squad_at_the_same_tiles(self):
        self.assertEqual(joins.joined([self.state(), self.state()], self.MEMBERS), {"0:1": [10, 70], "1:2": [11, 71]})
        for other in (self.state(grids=(10, 12)), self.state(grids=(10,)), self.state(life=(70, 1)), self.state(pose=False),
                      self.state(ready=False), {"ready": True}):
            with self.subTest(other=other):
                self.assertIsNone(joins.joined([self.state(), other], self.MEMBERS))
        self.assertIsNone(joins.joined([], self.MEMBERS))

    def test_exactly_one_client_owns_a_merc(self):
        self.assertEqual(joins.owner_of([{"assigned": [[0, 1]]}, {"assigned": [[1, 2]]}], [1, 2]), 1)
        for states in ([{"assigned": []}, {"assigned": []}], [{"assigned": [[1, 2]]}, {"assigned": [[1, 2]]}]):
            with self.subTest(states=states), self.assertRaises(joins.SmokeFailure):
                joins.owner_of(states, [1, 2])

    def test_the_walk_lines(self):
        seeded = ("[co-op entry test] joining squad seeded: staying=31:32 (2 mercs); walking=30:31 (2 mercs); minute=1860\n"
                  "[co-op entry test] joining squad nears A9: group=30:31; arrival=1951; minute=1949\n")
        self.assertEqual(joins.records(joins.SEEDED, seeded)[0]["walking_inc"], 31)
        self.assertEqual(joins.records(joins.NEARS, seeded)[0]["arrival"], 1951)


if __name__ == "__main__":
    unittest.main()
