"""Drassen leg probe helpers: stock's map order with the mouse (S5b)."""
import time
import unittest
from unittest.mock import patch

import full_engine_coop_installed_campaign as campaign
import full_engine_coop_installed_drassen_leg as leg

CENTRES = {(9, 1): [700, 90], (11, 4): [760, 180], (13, 4): [820, 180]}


class MapProbe:
    """Answers MAP and CLICK as the test client does through one route plot:
    the first click starts it from the squad's sector, the second plots the
    route to the target and waits for the third."""

    def __init__(self, squad, target, group):
        self.squad, self.target, self.group = list(squad), list(target), list(group)
        self.clicks, self.replies, self.sent = [], {}, 0

    def send(self, verb, *args):
        self.sent += 1
        if verb == "CLICK":
            self.clicks.append(list(args))
            self.replies[self.sent] = {"kind": "click", "queued": True}
        elif verb == "MAP":
            plotting = len(self.clicks) in (1, 2)
            confirming = len(self.clicks) == 2
            self.replies[self.sent] = {
                "kind": "map", "shown": True, "centre": CENTRES[tuple(args)], "plotting": plotting,
                "from": self.squad if plotting else [0, 0], "group": self.group if plotting else [0, 0],
                "confirming": confirming, "destination": self.target if confirming else [0, 0],
                "route": [self.squad, self.target] if confirming else []}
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
    def test_a_reorder_plots_from_where_the_battle_left_the_squad(self):
        probe = MapProbe([11, 4], leg.D13, [3, 4])
        done = screen(action_result={"request_id": 1})
        with patch.object(campaign, "validate_ui", return_value=True), \
                patch.object(campaign, "query", return_value=screen()), \
                patch.object(campaign, "wait_ui", return_value=done), \
                patch.object(campaign, "require_applied") as applied, \
                patch.object(leg, "wait_ui", return_value=screen()):
            identity, receipt = leg.order_route(probe, None, 5, leg.D13, [11, 4])
        # The squad's sector, then the destination twice: plot, then confirm.
        self.assertEqual(probe.clicks, [[760, 180, "LEFT"], [820, 180, "LEFT"], [820, 180, "LEFT"]])
        self.assertEqual((identity, receipt), ([3, 4], {"request_id": 1}))
        applied.assert_called_once_with({"request_id": 1}, screen(), campaign.TRAVEL_ACTION, [3, 4], leg.D13)

    def test_a_plot_that_takes_another_squad_sends_nothing(self):
        probe = MapProbe([9, 1], leg.D13, [5, 6])
        with patch.object(campaign, "validate_ui", return_value=True), \
                patch.object(campaign, "query", return_value=screen()), \
                patch.object(campaign, "wait_ui", return_value=screen()), \
                patch.object(campaign, "require_applied") as applied:
            with self.assertRaises(campaign.SmokeFailure):
                campaign.order_travel(probe, screen(), [9, 1], leg.D13, time.monotonic() + 5, None)
        self.assertEqual(len(probe.clicks), 1)
        applied.assert_not_called()

    def test_no_order_while_a_decision_waits(self):
        probe = MapProbe([9, 1], leg.D13, [3, 4])
        with patch.object(campaign, "validate_ui", return_value=True):
            with self.assertRaises(campaign.SmokeFailure):
                campaign.order_travel(probe, screen(decision=4), [9, 1], leg.D13, time.monotonic() + 5, None)
        self.assertEqual(probe.clicks, [])

    def test_the_travel_keys_are_gone(self):
        self.assertFalse(hasattr(leg, "next_key"))
        self.assertFalse(any(name.startswith("KEY_") for name in vars(leg)))


if __name__ == "__main__":
    unittest.main()
