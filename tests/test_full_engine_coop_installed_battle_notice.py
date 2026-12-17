from copy import deepcopy
import unittest
from unittest.mock import patch

import full_engine_coop_installed_battle_notice as battle_notice
from test_full_engine_coop_installed_hiring_restore import snapshot
from test_full_engine_coop_installed_meanwhile import box

DEFEAT = "Your squad was defeated at A9 (level 0)."
CAPTURE = "Your unconscious mercs were captured at A9 (level 0). Enemy forces have taken control of this sector."


def view(**changes):
    return dict(dict(request=1, kind="battle_notice_ui", ready=True, session=2, control_revision=4,
                     groups_revision=3, notice=8, outcome=1, x=9, y=1, z=0, sector_control_lost=False, militia_lost=0,
                     enemies_killed=0, enabled=True, pending=False, box=box()), **changes)


def drawn(text=DEFEAT, **changes):
    return view(box=box(text, ("OK",)), **changes)


def feedback(result=None):
    return dict(request=2, kind="campaign_ui", ready=False, action_pending=False, time_pending=False,
                action_result=result, time_result=None)


def receipt():
    return dict(request_id=2, action=9, session=2, control_revision=4, groups_revision=3,
                decision=8, group=[0, 0], destination=[0, 0], outcome=1, native_detail=0,
                result_control_revision=5, result_groups_revision=3)


class Probe:
    def __init__(self):
        self.commands = []

    def send(self, *args):
        self.commands.append(args)
        return len(self.commands)

    def receive(self, request, kind, *_args):
        return dict(request=request, kind=kind, queued=True, key=self.commands[-1][-1],
                    queued_events=2, input_count=len(self.commands))


class BattleNoticeTests(unittest.TestCase):
    def scenario(self, shown=None, result=None):
        values = [view(), view()]
        campaigns = snapshot()["campaign"]
        for index, value in enumerate(campaigns):
            value.update(session=2, phase=3, time_control_revision=4, paused=True, compression_active=False,
                         local_leader=index == 0)
        probes = [Probe(), Probe()]
        evidence = {}
        with patch.object(battle_notice, "paired_query", side_effect=[values, campaigns]), \
                patch.object(battle_notice, "query", side_effect=[feedback(), shown or drawn(), feedback(result or receipt())]):
            battle_notice.acknowledge_defeat(probes, lambda: None, float("inf"), evidence)
        return probes, evidence

    def test_nonleader_answers_stocks_ok_box_with_one_key_and_exact_native_receipt(self):
        probes, evidence = self.scenario()
        self.assertEqual(probes[0].commands, [])
        self.assertEqual(probes[1].commands, [("BATTLE_NOTICE_INPUT", 2, 4, 3, 8, 1)])
        result = evidence["battle_notice_acknowledgements"][0]
        self.assertTrue(result["applied"] and result["nonleader"])
        self.assertEqual(result["receipt"], receipt())
        self.assertEqual(result["box"], drawn()["box"])
        self.assertTrue(all(value["replay_forbidden"] for value in result["inputs"]))

    def test_wrong_native_outcome_or_sector_never_gets_acknowledged(self):
        for changed in (dict(view(), outcome=2), dict(view(), outcome=3), dict(view(), x=10)):
            probes = [Probe(), Probe()]
            with patch.object(battle_notice, "paired_query", return_value=[changed, changed]), self.assertRaises(battle_notice.MovementFailure):
                battle_notice.acknowledge_defeat(probes, lambda: None, float("inf"), {})
            self.assertFalse(any(probe.commands for probe in probes))

    def test_changed_or_foreign_box_gets_no_answer(self):
        for changed in (drawn(notice=9), drawn(control_revision=5), drawn(enabled=False), drawn(CAPTURE),
                        view(box=box(DEFEAT, ("YES", "NO"))), view(box=box(DEFEAT, ("Skip",)))):
            with self.subTest(changed=changed), self.assertRaises(battle_notice.MovementFailure):
                self.scenario(shown=changed)

    def test_cached_wrong_or_rejected_receipt_cannot_certify_an_answer(self):
        for changed in (dict(receipt(), action=8), dict(receipt(), decision=9), dict(receipt(), session=3),
                        dict(receipt(), outcome=6), dict(receipt(), native_detail=1)):
            with self.subTest(changed=changed), self.assertRaises(battle_notice.MovementFailure):
                self.scenario(result=changed)

    def test_loss_observation_classifies_actual_outcome_without_sending_input(self):
        for outcome in (1, 3):
            probes = [Probe(), Probe()]
            observed = dict(view(), outcome=outcome, sector_control_lost=True)
            with patch.object(battle_notice, "paired_query", return_value=[observed, observed]):
                views = battle_notice.observe_loss(probes, lambda: None, float("inf"), {})
            self.assertEqual(views[0]["outcome"], outcome)
            self.assertFalse(any(probe.commands for probe in probes))
        for outcome, lost in ((2, True), (4, True), (1, False), (3, False)):
            observed = dict(view(), outcome=outcome, sector_control_lost=lost)
            with patch.object(battle_notice, "paired_query", return_value=[observed, observed]), self.assertRaises(battle_notice.MovementFailure):
                battle_notice.observe_loss([Probe(), Probe()], lambda: None, float("inf"), {})

    def test_capture_requires_exact_shared_capture_and_sector_loss(self):
        for outcome, lost in ((1, True), (3, False), (4, True)):
            probes = [Probe(), Probe()]
            changed = dict(view(), outcome=outcome, sector_control_lost=lost)
            with patch.object(battle_notice, "paired_query", return_value=[changed, changed]), self.assertRaises(battle_notice.MovementFailure):
                battle_notice.acknowledge_capture(probes, lambda: None, float("inf"), {})
            self.assertFalse(any(probe.commands for probe in probes))
        probes, evidence = [Probe(), Probe()], {}
        captured = dict(view(), outcome=3, sector_control_lost=True)
        campaigns = snapshot()["campaign"]
        for index, campaign in enumerate(campaigns):
            campaign.update(session=2, phase=3, time_control_revision=4, paused=True, compression_active=False, local_leader=index == 0)
        with patch.object(battle_notice, "paired_query", side_effect=[[captured, captured], campaigns]), \
                patch.object(battle_notice, "query", side_effect=[feedback(), dict(captured, box=box(CAPTURE, ("OK",))),
                                                                  feedback(receipt())]):
            battle_notice.acknowledge_capture(probes, lambda: None, float("inf"), evidence)
        self.assertTrue(evidence["battle_notice_acknowledgements"][0]["applied"])
        self.assertEqual(probes[1].commands, [("BATTLE_NOTICE_INPUT", 2, 4, 3, 8, 1)])

    def test_malformed_ui_cannot_enable_input(self):
        missing = view(); del missing["box"]
        for changed in (view(armed=0), view(notice=0), missing, view(box=dict(box(), extra=1)),
                        view(box=dict(box(DEFEAT, ("OK",)), button_count=0)), view(box=dict(box(), rect=[0, 0])),
                        view(pending=True), view(enabled=1), view(extra=3)):
            with self.subTest(changed=changed), self.assertRaises(battle_notice.MovementFailure):
                battle_notice.validate(changed)
        value = view(); before = deepcopy(value)
        self.assertTrue(battle_notice.validate(value))
        self.assertEqual(value, before)


if __name__ == "__main__":
    unittest.main()
