"""Fought-battle probe helpers."""
import unittest
from unittest import mock

import full_engine_coop_installed_fought_battle as fought


def _actor(slot, grid, life=80, hostile=False, **fields):
    return {"slot": slot, "inc": 1, "grid": grid, "life": life, "hostile": hostile, "active": True, "in_sector": True,
            "pose": True, **fields}


def _state(actors, assigned=(), columns=160):
    return {"columns": columns, "rows": 160, "assigned": [list(identity) for identity in assigned], "actors": actors}


class FoughtBattleProbeTests(unittest.TestCase):
    def test_arguments(self):
        self.assertEqual(fought.parse_arguments([]).battle_seconds, 1800)
        for argv in (["--timeout-seconds", "0"], ["--battle-seconds", "10"], ["--stop-at-turn", "201"],
                     ["--stop-at-turn", "3", "--stop-in-real-time"], ["--stop-after-a-death", "--stop-in-real-time"]):
            with self.subTest(argv=argv), self.assertRaises(SystemExit):
                fought.parse_arguments(argv)

    def test_distance_counts_diagonal_steps_once(self):
        self.assertEqual(fought.distance(160, 0, 3 * 160 + 2), 3)
        self.assertEqual(fought.distance(160, 5, 5), 0)

    def test_only_this_clients_conscious_mercs_act(self):
        state = _state([_actor(0, 1), _actor(1, 2), _actor(2, 3, life=10), _actor(3, 4, in_sector=False)],
                       [(0, 1), (2, 1), (3, 1)])
        self.assertEqual([merc["slot"] for merc in fought.own_mercs(state)], [0])

    def test_targets_are_the_seen_living_enemies_the_nearest_standing_first(self):
        merc = _actor(0, 0)
        state = _state([merc, _actor(20, 9, hostile=True), _actor(21, 4, hostile=True), _actor(22, 2, 10, True),
                        _actor(23, 1, 0, True), _actor(24, 3, hostile=True, pose=False)], [(0, 1)])
        self.assertEqual([enemy["slot"] for enemy in fought.targets_for(state, merc)], [21, 20, 22])

    def test_the_walk_goes_straight_towards_the_enemy(self):
        self.assertEqual(fought.towards(160, 0, 20 * 160 + 10, 6), 6 * 160 + 3)
        self.assertEqual(fought.towards(160, 20 * 160 + 10, 0, 6), 14 * 160 + 7)
        self.assertEqual(fought.towards(160, 0, 3 * 160, 6), 3 * 160)

    def test_a_merc_looks_from_all_sides_in_turn(self):
        middle = 80 * 160 + 80
        places = [fought.around(160, 160, middle, turn) for turn in range(8)]
        self.assertEqual(len(set(places)), 8)
        self.assertEqual({fought.distance(160, middle, place) for place in places}, {fought.AROUND})
        self.assertIsNone(fought.around(160, 160, 3 * 160 + 80, 0))
        self.assertIsNone(fought.around(160, 160, 80 * 160 + 157, 1))

    def test_no_shot_past_a_teammate(self):
        # A shooter at row 10, the enemy five tiles east: a teammate between them is in the way, one beside the
        # line, behind the shooter or beyond the enemy is not.
        shooter, enemy = 10 * 160 + 10, 10 * 160 + 15
        self.assertTrue(fought.friend_in_the_way(160, shooter, enemy, {10 * 160 + 12}))
        self.assertFalse(fought.friend_in_the_way(160, shooter, enemy, {11 * 160 + 12, 10 * 160 + 9, 10 * 160 + 16}))
        self.assertTrue(fought.friend_in_the_way(160, 0, 4 * 160 + 4, {2 * 160 + 2}))     # on a diagonal
        self.assertFalse(fought.friend_in_the_way(160, shooter, shooter + 1, {shooter + 1}))   # next to each other

    def test_a_walk_keeps_points_to_react_with(self):
        self.assertEqual([fought.stride_for(points) for points in (-20, 40, 47, 48, 64, 100)], [0, 0, 0, 1, 3, 5])

    def test_the_best_shot_is_worth_its_points(self):
        def shot(aim, chance, ap, outcome=1, available=100, computed=True):
            return {"slot": 20, "inc": 1}, aim, {"outcome": outcome, "computed": computed, "chance": chance, "ap": ap, "available": available}
        self.assertEqual(fought.best_shot([shot(0, 30, 30), shot(2, 50, 45)])[1], 2)
        self.assertEqual(fought.best_shot([shot(0, 30, 20), shot(2, 35, 60)])[1], 0)
        for answers in ([], [shot(0, 24, 10)], [shot(0, 90, 10, outcome=2)], [shot(0, 90, 60, available=50)],
                        [shot(0, 90, 10, computed=False)]):
            with self.subTest(answers=answers):
                self.assertIsNone(fought.best_shot(answers))
        # Up close a coarse "0" is no reason to hold fire: aimed as well as the points allow.
        near = {(20, 1)}
        self.assertEqual(fought.best_shot([shot(0, 0, 20), shot(1, 0, 40), shot(2, 0, 120)], near)[1], 1)
        self.assertEqual(fought.best_shot([shot(0, 30, 20), shot(1, 0, 40)], near)[1], 0)
        self.assertIsNone(fought.best_shot([shot(0, 0, 20)], {(21, 1)}))
        self.assertIsNone(fought.best_shot([shot(0, 90, 10, outcome=2)], near))

    def test_a_killed_enemy_is_counted_though_no_longer_hostile(self):
        with mock.patch.object(fought, "_secured_marker_sectors", return_value=[]):
            record = {}
            fight = fought.Fight([], None, None, 60, record)
        for life, hostile in ((50, True), (31, True), (0, False)):
            # A bystander was never an enemy.
            state = _state([_actor(20, 900, life, hostile), _actor(90, 901, 0)])
            state.update(turn_serial=3, in_combat=True)
            fight.observe([state, state])
        self.assertEqual((record["enemies_seen"], record["enemies_down"], fight.enemies), (1, 1, {(20, 1): 0}))

    def test_an_order_sent_again_under_a_new_number_is_answered_by_that_number(self):
        def state(command, status, reason, outstanding=0):
            return {"receipt": {"command": command, "status": status, "reason": reason}, "outstanding": outstanding}
        self.assertEqual(fought.answer(state(10, 3, 0), 10), (3, 0))
        self.assertEqual(fought.answer(state(11, 2, 12), 10), (2, 12))
        self.assertEqual(fought.answer(state(10, 5, 21), 10), (5, 21))   # an interrupt came before the shot
        self.assertEqual(fought.answer(state(10, 4, 18), 10), (4, 18))   # taken, and then dropped by the server
        for value in ({"receipt": None, "outstanding": 10}, state(9, 2, 12, 10), state(10, 1, 0, 10), state(10, 2, 9, 11)):
            with self.subTest(value=value):
                self.assertIsNone(fought.answer(value, 10))

    def test_an_order_let_go_for_a_fresh_picture_is_stale(self):
        # A merc went down: the client took a fresh picture and let the order go; the server never ran it.
        for value in ({"receipt": None, "outstanding": 0}, {"receipt": {"command": 9, "status": 2, "reason": 12}, "outstanding": 0}):
            with self.subTest(value=value):
                final = fought.answer(value, 10)
                self.assertEqual(final, (None, fought.DROPPED))
                self.assertIn(final[1], fought.STALE)

    def test_an_order_given_as_the_time_runs_out_is_no_missing_answer(self):
        sent = mock.Mock()
        sent.receive.return_value = {"submitted": True, "command": 7}
        for over, expected in ((True, "stale"), (False, None)):
            with self.subTest(over=over), mock.patch.object(fought, "_secured_marker_sectors", return_value=[]):
                fight = fought.Fight([sent, sent], None, None, 600, {})
                with mock.patch.object(fought.time, "monotonic", return_value=fight.deadline if over else 0) as clock:
                    if over:
                        self.assertEqual(fight.order(0, "MOVE", 0, 1, 5), expected)
                        continue
                    clock.side_effect = [0, 100, 100]   # sent, and a minute later still no answer
                    fight.deadline = 600
                    with self.assertRaises(fought.SmokeFailure):
                        fight.order(0, "MOVE", 0, 1, 5)

    def test_an_enemy_interrupt_may_bring_a_surrender_offer(self):
        merc = _actor(0, 1, interrupt_eligible=False, ap=40)
        state = {**_state([merc], [(0, 1)]), "interrupt_serial": 6, "commands_blocked": False, "team": 1}
        with mock.patch.object(fought, "_secured_marker_sectors", return_value=[]), \
                mock.patch.object(fought.time, "sleep"), mock.patch.object(fought.time, "monotonic", return_value=0.0), \
                mock.patch.object(fought, "answer_if_offered", return_value=True) as offered:
            fight = fought.Fight([None, None], None, None, 600, {})
            fight.order = mock.Mock()
            fight.interrupt([state, state])
            offered.assert_called_once()
            self.assertEqual(offered.call_args.args[3], "continue-fighting")
            fight.order.assert_not_called()
            offered.reset_mock()
            fight.interrupt([{**state, "team": fought.PLAYER_TEAM}] * 2)   # the players' own interrupt: no offer to look for
            offered.assert_not_called()

    def test_a_pass_counts_once_the_server_took_it(self):
        merc = _actor(0, 1, interrupt_eligible=True, ap=0)
        state = {**_state([merc], [(0, 1)]), "interrupt_serial": 9, "commands_blocked": True, "team": fought.PLAYER_TEAM}
        with mock.patch.object(fought, "_secured_marker_sectors", return_value=[]), \
                mock.patch.object(fought.time, "sleep"), mock.patch.object(fought.time, "monotonic", return_value=0.0) as clock:
            fight = fought.Fight([None, None], None, None, 600, {})
            fight.order = mock.Mock(side_effect=["not sent", "refused", "applied"])
            fight.interrupt([state])
            fight.order.assert_not_called()         # a line or a shot of somebody's: no order counts yet
            state["commands_blocked"] = False
            for passes in (0, 0, 1, 1):
                fight.interrupt([state])
                self.assertEqual(fight.record["passes"], passes)
            self.assertEqual(fight.order.call_count, 3)
            clock.return_value = fought.INTERRUPT_SECONDS + 1.0
            with self.assertRaisesRegex(fought.SmokeFailure, "interrupt 9 is still open"):
                fight.interrupt([state])
            fight.interrupt([{**state, "interrupt_serial": 10, "commands_blocked": True}])   # another one: time anew

    def test_the_stop_waits_for_its_moment(self):
        turn = {"in_combat": True, "turn_based": True, "team": 0, "interrupt_phase": 0}
        at = fought.stop_in_turn(3)
        self.assertTrue(at(turn, {"turns": 3}) and at(turn, {"turns": 5}))
        for state, turns in ((turn, 2), ({**turn, "team": 1}, 3), ({**turn, "interrupt_phase": 2}, 3),
                             ({**turn, "in_combat": False}, 3)):
            with self.subTest(state=state, turns=turns):
                self.assertFalse(at(state, {"turns": turns}))
        self.assertTrue(fought.stop_after_a_death(turn, {"turns": 3, "dead": 1}))
        self.assertFalse(fought.stop_after_a_death(turn, {"turns": 3, "dead": 0}))
        self.assertFalse(fought.stop_after_a_death({**turn, "team": 1}, {"turns": 3, "dead": 1}))
        self.assertTrue(fought.stop_in_real_time({"in_combat": False}, {"turns": 4}))
        self.assertFalse(fought.stop_in_real_time({"in_combat": False}, {"turns": 0}))   # it has not begun
        self.assertFalse(fought.stop_in_real_time(turn, {"turns": 4}))

    def test_the_search_visits_every_square_the_nearest_first(self):
        middles = fought.cells(160, 160)
        self.assertEqual(len(middles), 14 * 14)
        self.assertTrue(all(0 <= grid < 160 * 160 for grid in middles.values()))
        done, grid = set(), 0
        self.assertEqual(fought.next_cell(160, middles, done, grid), (0, 0))
        while (cell := fought.next_cell(160, middles, done, grid)) is not None:
            done.add(cell)
            grid = middles[cell]
        self.assertEqual(done, set(middles))

    def test_the_search_opens_the_nearest_closed_door(self):
        doors = {330: False, 20: False, 4: True}
        self.assertEqual(fought.next_door(160, doors, set(), [0, 331]), (1, 1, 330))
        self.assertEqual(fought.next_door(160, doors, {330}, [0, 331]), (9, 1, 20))
        self.assertIsNone(fought.next_door(160, doors, {330, 20}, [0, 331]))

    def test_somebody_else_leads_the_search_when_the_first_merc_is_shut_in(self):
        # Seen in the palace's basement: a merc in a doorway with a teammate right behind them could not take a step,
        # and nobody else was asked.
        states = [_state([_actor(0, 10626), _actor(1, 10786)], [(slot, 1)]) for slot in (0, 1)]
        with mock.patch.object(fought, "_secured_marker_sectors", return_value=[]):
            fight = fought.Fight([None, None], None, None, 600, {})
            fight.won = lambda: True    # do not wait for them to arrive
            asked = []
            fight.walk = lambda sender, merc, *_: asked.append(merc["slot"]) or merc["slot"] != 0
            fight.search(states)
            self.assertEqual((asked, len(fight.closed_off)), ([0], 1))
            asked.clear()
            fight.search(states)
            self.assertEqual((asked, len(fight.closed_off)), ([1, 0], 1))

    def test_a_door_is_clicked_until_it_is_open(self):
        with mock.patch.object(fought, "_secured_marker_sectors", return_value=[]):
            for answers, opens_at, expected in ((["applied", "applied"], 2, True), (["applied", "refused", "refused"], 9, False), (["refused", "applied"], 2, True),
                                                (["applied"] * (5 + fought.FORCE_TRIES + fought.PICK_TRIES), 99, False),
                                                (["applied", "locked", "applied", "locked", "applied", "applied"], 6, True),
                                                (["locked", "refused", "refused"], 9, False),
                                                (["not sent", "applied"], 2, True), (["not sent"] * 4, 9, False)):
                with self.subTest(answers=answers):
                    fight = fought.Fight([None, None], None, None, 600, {})
                    fight.order = mock.Mock(side_effect=answers)
                    fight.walk = mock.Mock(return_value=True)
                    fight.stand_still = mock.Mock(side_effect=lambda *_, **__: fight.doors.update(
                        {7: fight.order.call_count >= opens_at}) or {})
                    self.assertEqual(fight.open_door(0, _actor(0, 1), 7), expected)
                    self.assertEqual((fight.order.call_count, fight.record["doors"]), (len(answers), int(expected)))
                    self.assertEqual(fight.walk.call_count, min(3, answers.count("not sent")))

    def test_a_door_that_shocks_is_disarmed_before_the_next_kick(self):
        with mock.patch.object(fought, "_secured_marker_sectors", return_value=[]):
            for hurt_to, actions, opened in ((70, [fought.FORCE, fought.UNTRAP, fought.FORCE], True), (20, [fought.FORCE], False)):
                with self.subTest(hurt_to=hurt_to):
                    fight = fought.Fight([None, None], None, None, 600, {})
                    taken, merc = [], {**_actor(0, 1), "life": 90}

                    def order(_, verb, *arguments):
                        if verb == "DOOR_ACTION":
                            taken.append(arguments[-1])
                            return "applied"
                        return "locked"

                    def stand_still(*_, **__):
                        fight.doors[7] = len(taken) == 3
                        return {"life": hurt_to}

                    fight.order, fight.stand_still = order, stand_still
                    self.assertEqual((fight.open_door(0, merc, 7), taken), (opened, actions))
                    self.assertEqual(7 in fight.trapped, not opened)

    def test_a_lock_that_holds_against_the_boot_is_picked_by_a_merc_with_a_kit(self):
        kicks = [fought.FORCE] * fought.KICKS_FIRST
        with mock.patch.object(fought, "_secured_marker_sectors", return_value=[]):
            for kit, actions in ((True, kicks + [fought.LOCKPICK, fought.LOCKPICK]),
                                 (False, kicks + [fought.LOCKPICK, fought.FORCE, fought.FORCE])):
                with self.subTest(kit=kit):
                    fight = fought.Fight([None, None], None, None, 600, {})
                    taken = []

                    def order(_, verb, *arguments):
                        if verb != "DOOR_ACTION":
                            return "locked"
                        taken.append(arguments[-1])
                        return "applied" if kit or arguments[-1] != fought.LOCKPICK else "refused"

                    def stand_still(*_, **__):
                        fight.doors[7] = len(taken) == len(actions)
                        return {"life": 90}

                    fight.order, fight.stand_still = order, stand_still
                    self.assertEqual((fight.open_door(0, {**_actor(0, 1), "life": 90}, 7), taken), (True, actions))
                    self.assertEqual(fight.record.get("picks", 0), 2 if kit else 0)
                    # Who was refused the pick is not asked again at the next door.
                    self.assertEqual((0, 1) in fight.no_kit, not kit)


if __name__ == "__main__":
    unittest.main()
