"""Drassen leg probe helpers: stock's map order with the mouse (S5b)."""
import time
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import full_engine_coop_installed_campaign as campaign
import full_engine_coop_installed_drassen_leg as leg
import full_engine_coop_installed_travel_refusal as travel_refusal

CENTRES = {(9, 1): [700, 90], (11, 4): [760, 180], (13, 4): [820, 180]}


class MapProbe:
    """Answers MAP and CLICK as the test client does through one route plot:
    a click selects the squad's sector, the next opens stock's move box, the
    squad's line marks it and the plot line starts the plot; then a click plots
    the route to the target and waits for the next. With `refusal` the squad's
    line brings a box with these words instead."""
    LINES = {"squad": [500, 50], "plot": [500, 70], "cancel": [500, 80]}
    OK = [600, 300]

    def __init__(self, squad, target, group, refusal="", note=False):
        self.squad, self.target, self.group = list(squad), list(target), list(group)
        self.clicks, self.replies, self.sent = [], {}, 0
        self.refusal, self.stage, self.message = refusal, "map", ""
        self.note = note  # stock's message in the middle of the map, which takes the next click there

    def clicked(self, point):
        if self.note:
            self.note = False
            return
        steps = {("map", tuple(CENTRES[tuple(self.squad)])): "selected",
                 ("selected", tuple(CENTRES[tuple(self.squad)])): "box",
                 ("box", tuple(self.LINES["squad"])): "marked",
                 ("marked", tuple(self.LINES["plot"])): "plotting",
                 ("plotting", tuple(CENTRES[tuple(self.target)])): "confirming",
                 ("confirming", tuple(CENTRES[tuple(self.target)])): "sent"}
        if self.message:
            self.message = "" if point == self.OK else self.message
        elif self.stage == "box" and point == self.LINES["squad"] and self.refusal:
            self.message = self.refusal
        elif self.stage in ("box", "marked") and point == self.LINES["cancel"]:
            self.stage = "selected"
        else:
            self.stage = steps[(self.stage, tuple(point))]

    def send(self, verb, *args):
        self.sent += 1
        if verb == "CLICK":
            self.clicks.append(list(args))
            self.clicked(list(args[:2]))
            self.replies[self.sent] = {"kind": "click", "queued": True}
        elif verb == "MAP":
            plotting = self.stage in ("plotting", "confirming")
            confirming = self.stage == "confirming"
            box = self.stage in ("box", "marked")
            lines = [{"kind": kind, "at": at, "marked": kind == "squad" and self.stage == "marked", "group": self.group}
                     for kind, at in self.LINES.items() if box and (kind != "plot" or self.stage == "marked")]
            self.replies[self.sent] = {
                "kind": "map", "shown": True, "centre": CENTRES[tuple(args)], "plotting": plotting,
                "from": self.squad if plotting else [0, 0], "group": self.group if plotting else [0, 0],
                "confirming": confirming, "destination": self.target if confirming else [0, 0],
                "route": [self.squad, self.target] if confirming else [],
                "selected": {"shown": self.stage in ("selected", "box", "marked"), "x": self.squad[0], "y": self.squad[1]},
                "militia": {"note": {"shown": self.note}},
                "route_box": {"move": box, "busy": box or bool(self.message), "lines": lines, "message": self.message,
                              "buttons": [self.OK] if self.message else [],
                              "squads": [{"group": self.group, "may_order": True}]}}
        else:
            raise AssertionError(f"unexpected {verb}")
        return self.sent

    def receive(self, request, kinds, deadline, guard):
        return self.replies.pop(request)


def screen(**changes):
    value = {"ready": True, "enabled": True, "action_pending": False, "time_pending": False, "decision": 0,
             "selected": [3, 4], "session": 7, "action_result": None}
    value.update(changes)
    return value


class DrassenLegProbeTests(unittest.TestCase):
    def setUp(self):
        """A dead merc's group, then the squad [3, 4], in each sector these orders start from."""
        def group(slot, x, y, assignment):
            return {"slot": slot, "inc": slot + 1, "x": x, "y": y, "z": 0, "between": False, "members": [{"assignment": assignment}]}
        shown = {"groups": [group(7, 9, 1, 57), group(7, 11, 4, 43), group(3, 9, 1, 0), group(3, 11, 4, 0)]}
        patcher = patch.object(travel_refusal, "paired_query", return_value=[shown, shown])
        patcher.start()
        self.addCleanup(patcher.stop)
        self.shown = shown

    def test_only_a_squad_is_sent_not_those_left_behind(self):
        self.assertEqual(travel_refusal.squad_in(self.shown, [9, 1]), [3, 4])
        with self.assertRaises(campaign.SmokeFailure):
            travel_refusal.squad_in({"groups": self.shown["groups"][:2]}, [9, 1])

    def test_a_reorder_plots_from_where_the_battle_left_the_squad(self):
        probe = MapProbe([11, 4], leg.D13, [3, 4])
        done = screen(action_result={"request_id": 1})
        with patch.object(campaign, "validate_ui", return_value=True), \
                patch.object(campaign, "query", return_value=screen()), \
                patch.object(campaign, "wait_ui", return_value=done), \
                patch.object(travel_refusal, "require_applied") as applied, \
                patch.object(travel_refusal, "refusal_of", return_value=None), \
                patch.object(travel_refusal, "wait_ui", return_value=screen()):
            identity, receipt = travel_refusal.travel_without_the_wounded(
                [None, probe], None, 5, 1, [11, 4], leg.D13, [])
        # The squad's sector twice, its line and the plot line of the move box, then the destination twice.
        self.assertEqual(probe.clicks, [[760, 180, "LEFT"], [760, 180, "LEFT"], [500, 50, "LEFT"], [500, 70, "LEFT"],
                                        [820, 180, "LEFT"], [820, 180, "LEFT"]])
        self.assertEqual((identity, receipt), ([3, 4], {"request_id": 1}))
        applied.assert_called_once_with({"request_id": 1}, screen(), campaign.TRAVEL_ACTION, [3, 4], leg.D13,
                                        clock_running=True)

    def test_a_merc_too_injured_stays_behind_and_the_squad_goes(self):
        left_behind = []
        refused = screen(action_result={"request_id": 1})
        gone = screen(action_result={"request_id": 2})
        with patch.object(travel_refusal, "wait_ui", return_value=screen()), \
                patch.object(travel_refusal, "send_travel", side_effect=[({}, screen(), refused), ({}, screen(), gone)]), \
                patch.object(travel_refusal, "refusal_of", side_effect=[(travel_refusal.TOO_INJURED, 2), None]), \
                patch.object(travel_refusal, "refused_merc", return_value=[5, 6]), \
                patch.object(travel_refusal, "answer_refusal", return_value="Bull is too injured to travel!"), \
                patch.object(travel_refusal, "require_applied") as applied, \
                patch.object(travel_refusal, "make_patient") as patient:
            identity, receipt = travel_refusal.travel_without_the_wounded(
                [None, None], None, 5, 1, [9, 1], leg.D13, left_behind)
        patient.assert_called_once_with([None, None], None, 5, 1, [5, 6])
        self.assertEqual((identity, receipt), ([3, 4], {"request_id": 2}))
        self.assertEqual([merc["actor"] for merc in left_behind], [[5, 6]])
        applied.assert_called_once()

    def test_another_refusal_ends_the_trip(self):
        refused = screen(action_result={"request_id": 1})
        with patch.object(travel_refusal, "wait_ui", return_value=screen()), \
                patch.object(travel_refusal, "send_travel", return_value=({}, screen(), refused)), \
                patch.object(travel_refusal, "refusal_of", return_value=(42, 0)), \
                patch.object(travel_refusal, "require_applied", side_effect=campaign.SmokeFailure("refused")), \
                patch.object(travel_refusal, "make_patient") as patient:
            with self.assertRaises(campaign.SmokeFailure):
                travel_refusal.travel_without_the_wounded([None, None], None, 5, 1, [9, 1], leg.D13, [])
        patient.assert_not_called()

    def test_a_merc_too_tired_is_told_from_the_other_refusals(self):
        refused = screen(action_result={"request_id": 1})
        with patch.object(travel_refusal, "wait_ui", return_value=screen()), \
                patch.object(travel_refusal, "send_travel", return_value=({}, screen(), refused)), \
                patch.object(travel_refusal, "refusal_of", return_value=(travel_refusal.TOO_TIRED, 1)), \
                patch.object(travel_refusal, "answer_refusal", return_value="Vinny is too tired to travel."), \
                patch.object(travel_refusal, "make_patient") as patient:
            with self.assertRaises(travel_refusal.SquadTooTired) as tired:
                travel_refusal.travel_without_the_wounded([None, None], None, 5, 1, [9, 1], leg.D13, [])
        patient.assert_not_called()
        self.assertEqual((str(tired.exception), tired.exception.group), ("Vinny is too tired to travel.", [3, 4]))

    def test_a_plot_that_takes_another_squad_sends_nothing(self):
        probe = MapProbe([9, 1], leg.D13, [5, 6])
        with patch.object(campaign, "validate_ui", return_value=True), \
                patch.object(campaign, "query", return_value=screen()), \
                patch.object(campaign, "wait_ui", return_value=screen()), \
                patch.object(campaign, "require_applied") as applied:
            with self.assertRaises(campaign.SmokeFailure):
                campaign.order_travel(probe, screen(), [9, 1], leg.D13, time.monotonic() + 5, None)
        self.assertEqual(probe.stage, "box", "the move box has no line for the squad")
        applied.assert_not_called()

    def test_a_message_on_the_map_goes_first(self):
        probe = MapProbe([9, 1], leg.D13, [3, 4], note=True)
        campaign.start_plot(probe, [9, 1], [3, 4], time.monotonic() + 5, None)
        self.assertEqual(probe.stage, "plotting")
        self.assertEqual(probe.clicks[:3], [[700, 90, "RIGHT"], [700, 90, "LEFT"], [700, 90, "LEFT"]])

    def test_the_move_box_says_who_is_too_injured(self):
        probe = MapProbe([9, 1], leg.D13, [3, 4], "Bull is too injured to travel!")
        listed = {"shown": True, "team": {"shown": True, "members": [{"name": "Fox", "actor": [2, 3]},
                                                                      {"name": "Bull", "actor": [5, 6]}]}}
        left_behind = []

        def healed(*_):
            probe.refusal = ""
        with patch.object(campaign, "validate_ui", return_value=True), \
                patch.object(campaign, "query", return_value=screen()), \
                patch.object(campaign, "wait_ui", return_value=screen(action_result={"request_id": 1})), \
                patch.object(travel_refusal, "wait_ui", return_value=screen()), \
                patch.object(travel_refusal, "map_assign", return_value=listed), \
                patch.object(travel_refusal, "refusal_of", return_value=None), \
                patch.object(travel_refusal, "require_applied"), \
                patch.object(travel_refusal, "make_patient", side_effect=healed) as patient:
            identity, _ = travel_refusal.travel_without_the_wounded(
                [None, probe], None, 5, 1, [9, 1], leg.D13, left_behind)
        patient.assert_called_once_with([None, probe], None, 5, 1, [5, 6])
        self.assertEqual((identity, probe.stage), ([3, 4], "sent"))
        self.assertEqual(left_behind, [{"actor": [5, 6], "sector": [9, 1], "text": "Bull is too injured to travel!"}])

    def test_no_order_while_a_decision_waits(self):
        probe = MapProbe([9, 1], leg.D13, [3, 4])
        with patch.object(campaign, "validate_ui", return_value=True):
            with self.assertRaises(campaign.SmokeFailure):
                campaign.order_travel(probe, screen(decision=4), [9, 1], leg.D13, time.monotonic() + 5, None)
        self.assertEqual(probe.clicks, [])

    def test_the_travel_keys_are_gone(self):
        self.assertFalse(hasattr(leg, "next_key"))
        self.assertFalse(any(name.startswith("KEY_") for name in vars(leg)))


class FakeCampaign:
    """One squad in D13 on a running clock, and attacks there at the given hours."""

    def __init__(self, attacks, hour=3600):
        self.now, self.step, self.attacks, self.won = 0, hour, list(attacks), []
        self.timeout, self.guard, self.probes, self.evidence = 5, None, [None, None], {}

    def shared(self, *_):
        self.now += self.step
        due = bool(self.attacks) and self.now >= self.attacks[0][0] * 3600
        x, y = self.attacks[0][1] if due else (0, 0)
        status = {"phase": leg.STRATEGIC, "world_seconds": self.now, "compression_active": True,
                  "arrival": {"decision": 1 if due else 0, "kind": leg.BATTLE_DECISION, "x": x, "y": y, "z": 0}}
        return {"campaign": [{**status, "local_leader": True}, {**status, "local_leader": False}]}

    def enter_battle(self, arrival, follower):
        assert follower == 1

    def win_here(self):
        self.won.append(self.attacks.pop(0))


class SeededWinTests(unittest.TestCase):
    def wins(self, waves, late=0):
        """The triggers it takes when the enemy comes in so many waves, each in a later turn, and the
        first `late` triggers come just after the turn changed."""
        class Battle(leg.Leg):
            def __init__(self):
                self.run, self.sequence, self.timeout, self.evidence = leg.Path("run"), 0, 5, {}
                self.probes, self.guard, self.server = [None, None], lambda: None, None
        battle, seeds = Battle(), []
        waves += late
        turn = lambda: {"ready": True, "in_combat": len(seeds) < waves, "turn_serial": 1 if len(seeds) <= late else 3 * len(seeds),
                        "world": 2}
        battle.settled = lambda: [turn(), turn()]
        with patch.object(leg, "_states", lambda *_: [turn(), turn()]), patch.object(leg.time, "sleep"), \
                patch.object(leg, "log_text", lambda _: leg.TOO_LATE * min(late, len(seeds))), \
                patch.object(leg, "_secured_marker_sectors", lambda _: [4] + [5] * (len(seeds) == waves)), \
                patch.object(leg, "seed_victory", lambda _, states, number: seeds.append(number) or
                             {"turn_serial": states[0]["turn_serial"]}):
            battle.win_every_wave(4)
        self.assertEqual(battle.evidence["seeded_wins"], len(seeds) - late)
        return seeds

    def test_the_wave_from_next_door_is_won_too(self):
        self.assertEqual(self.wins(1), [1])
        self.assertEqual(self.wins(3), [1, 2, 3])

    def test_a_win_that_came_too_late_is_asked_for_again(self):
        self.assertEqual(self.wins(1, late=1), [1, 2])
        self.assertEqual(self.wins(2, late=2), [1, 2, 3, 4])


class CounterattackTests(unittest.TestCase):
    def hold(self, attacks):
        campaign = FakeCampaign(attacks)
        with patch.object(leg, "wait_shared", campaign.shared), patch.object(leg, "skip_scene", return_value=False), \
                patch.object(leg, "acknowledge_notice", return_value=False), patch.object(leg.time, "sleep"):
            leg.hold_leg(campaign, 60, leg.D13)
        return campaign

    def test_the_airport_is_held_once_a_day_passes_after_the_last_attack(self):
        campaign = self.hold([(10, leg.D13), (20, leg.D13)])
        self.assertEqual(len(campaign.won), 2)
        self.assertGreater(campaign.evidence["held_world_seconds"], 44 * 3600)

    def test_only_the_sectors_not_taken_on_the_way_are_travelled_to(self):
        def trips(taken):
            campaign = FakeCampaign([])
            campaign.evidence["battles"] = [{"sector": sector + [0]} for sector in taken]
            with patch.object(leg, "travel_leg") as travel, patch.object(leg, "hold_leg") as hold:
                leg.counterattack_leg(campaign, 60)
            hold.assert_called_once_with(campaign, 60, leg.D13)
            return [call.args[2:4] for call in travel.call_args_list]
        self.assertEqual(trips([leg.D13]), [(leg.D13, leg.C13), (leg.C13, leg.B13), (leg.B13, leg.D13)])
        self.assertEqual(trips([leg.B13, leg.C13, leg.D13]), [])
        self.assertEqual(trips([leg.C13, leg.D13]), [(leg.D13, leg.B13), (leg.B13, leg.D13)])

    def test_no_attack_or_one_elsewhere_is_a_failure(self):
        for attacks in ([], [(130, leg.D13)], [(10, leg.C13)]):
            with self.subTest(attacks=attacks), self.assertRaises(leg.SmokeFailure):
                self.hold(attacks)


class TiredSquad(FakeCampaign):
    """A squad that walks a sector an hour from D15 to D12 and stops in D14, with or without somebody asleep."""

    def __init__(self, asleep_hours):
        super().__init__([], 1800)
        self.asleep_hours, self.orders, self.x, self.left = asleep_hours, [], 15, 0

    def shared(self, *_):
        value = super().shared()
        if self.orders and (self.x > 14 or len(self.orders) > 1) and self.x > 12 and self.now - self.left >= 3600:
            self.x, self.left = self.x - 1, self.now
            self.halted = self.now
        value["groups"] = [{"groups": [{"slot": 3, "inc": 4, "x": self.x, "y": 4, "z": 0, "between": False,
                                        "members": [{"slot": 0, "inc": 1}]}]}] * 2
        return value

    def order(self, *_):
        self.orders.append(self.now)
        self.left = self.now
        return [3, 4], {"request_id": len(self.orders)}

    def sleepers(self, *_):
        return ["Bull"] if self.now - self.halted < self.asleep_hours * 3600 else []


class RefusedSquad(TiredSquad):
    """Stock refuses this squad's first order: somebody must sleep first."""

    def order(self, *_):
        if not self.slept:
            raise travel_refusal.SquadTooTired("Vinny is too tired to travel.", [3, 4])
        return super().order()

    def put_to_sleep(self, *_):
        self.slept, self.halted = True, self.now
        return ["Vinny"]


class TiredTests(unittest.TestCase):
    def test_a_scene_over_the_map_is_no_answer_about_sleep(self):
        squad = {"members": [{"slot": 0, "inc": 1}, {"slot": 2, "inc": 3}]}
        row = lambda slot, inc, name, asleep: {"actor": [slot, inc], "name": name, "asleep": asleep}
        hidden = {"shown": False, "team": {"shown": False, "members": []}}
        half = {"shown": True, "team": {"shown": True, "members": [row(0, 1, "Bull", True)]}}
        whole = {"shown": True, "team": {"shown": True, "members": [row(0, 1, "Bull", True), row(2, 3, "Gary", False),
                                                                    row(4, 5, "Ira", True)]}}
        for views, expected in (([hidden], None), ([half, whole], ["Bull"]), ([half, hidden], None)):
            def map_assign(probe, guard, deadline, predicate, what):
                return next(view for view in views if predicate(view))
            fake = SimpleNamespace(timeout=1, probes=[None], guard=None)
            with self.subTest(expected=expected), patch.object(travel_refusal, "map_assign", map_assign):
                self.assertEqual(leg.sleepers(fake, squad), expected)

    def test_a_squad_too_tired_to_leave_sleeps_first(self):
        squad = RefusedSquad(5)
        squad.slept = False
        with patch.object(leg, "wait_shared", squad.shared), patch.object(leg, "skip_scene", return_value=False), \
                patch.object(leg, "acknowledge_notice", return_value=False), patch.object(leg.time, "sleep"), \
                patch.object(leg, "sleepers", squad.sleepers), patch.object(leg, "put_to_sleep", squad.put_to_sleep), \
                patch.object(travel_refusal, "travel_without_the_wounded", squad.order):
            leg.travel_leg(squad, 60, [15, 4], [14, 4], must_fight=False)
        [rest] = squad.evidence["rests"]
        self.assertEqual((rest["refused"], rest["asleep"]), ("Vinny is too tired to travel.", ["Vinny"]))
        self.assertGreaterEqual(rest["until"] - rest["from"], 5 * 3600)
        self.assertEqual(len(squad.orders), 1)

    def travel(self, asleep_hours):
        squad = TiredSquad(asleep_hours)
        with patch.object(leg, "wait_shared", squad.shared), patch.object(leg, "skip_scene", return_value=False), \
                patch.object(leg, "acknowledge_notice", return_value=False), patch.object(leg.time, "sleep"), \
                patch.object(leg, "sleepers", squad.sleepers), \
                patch.object(travel_refusal, "travel_without_the_wounded", squad.order):
            leg.travel_leg(squad, 60, [15, 4], [12, 4], must_fight=False)
        return squad

    def test_a_squad_that_falls_asleep_rests_and_goes_on(self):
        squad = self.travel(7)
        self.assertEqual(len(squad.orders), 2)
        [rest] = squad.evidence["rests"]
        self.assertEqual((rest["sector"], rest["asleep"]), ([14, 4], ["Bull"]))
        self.assertGreaterEqual(rest["until"] - rest["from"], 7 * 3600)

    def test_a_squad_that_stops_awake_lost_its_route(self):
        with self.assertRaises(leg.SmokeFailure):
            self.travel(0)


if __name__ == "__main__":
    unittest.main()
