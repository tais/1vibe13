from copy import deepcopy
import unittest
from unittest.mock import patch

import full_engine_coop_installed_surrender as surrender
from test_full_engine_coop_installed_hiring_restore import snapshot
from test_full_engine_coop_installed_meanwhile import box


def view(**changes):
    return dict(dict(request=1, kind="surrender_ui", ready=True, session=2, control_revision=4,
                     groups_revision=3, offer=8, enabled=True, pending=False, box=box()), **changes)


def drawn(**changes):
    return view(box=box(surrender.OFFER_TEXT, ("YES", "NO")), **changes)


def feedback(result=None):
    return dict(request=2, kind="campaign_ui", ready=False, action_pending=False, time_pending=False,
                action_result=result, time_result=None)


def receipt():
    return dict(request_id=2, action=7, session=2, control_revision=4, groups_revision=3,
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


class SurrenderTests(unittest.TestCase):
    def scenario(self, choice="continue-fighting", shown=None, result=None):
        values = [view(), view()]
        campaigns = snapshot()["campaign"]
        for index, value in enumerate(campaigns):
            value.update(session=2, phase=3, time_control_revision=4, paused=True, compression_active=False,
                         local_leader=index == 0)
        absent = dict(request=3, kind="surrender_ui", ready=False)
        probes = [Probe(), Probe()]
        evidence = {}
        with patch.object(surrender, "paired_query", side_effect=[values, campaigns, [absent, absent]]), \
                patch.object(surrender, "query", side_effect=[feedback(), shown or drawn(), feedback(result or receipt())]):
            surrender.answer_if_offered(probes, lambda: None, float("inf"), choice, evidence)
        return probes, evidence

    def test_nonleader_answers_stocks_yes_no_box_with_n_and_exact_native_receipt(self):
        probes, evidence = self.scenario()
        self.assertEqual(probes[0].commands, [])
        self.assertEqual(probes[1].commands, [("SURRENDER_INPUT", 2, 4, 3, 8, 1)])
        result = evidence["surrender_answers"][0]
        self.assertTrue(result["applied"] and result["nonleader"])
        self.assertEqual(result["receipt"], receipt())
        self.assertEqual(result["box"], drawn()["box"])
        self.assertTrue(all(value["replay_forbidden"] for value in result["inputs"]))

    def test_no_choice_never_implicitly_refuses_surrender(self):
        with self.assertRaisesRegex(surrender.MovementFailure, "explicit --surrender-choice"):
            self.scenario(choice=None)

    def test_the_question_waits_for_the_enemys_words(self):
        campaigns = snapshot()["campaign"]
        for index, value in enumerate(campaigns):
            value.update(session=2, phase=3, time_control_revision=4, paused=True, compression_active=False,
                         local_leader=index == 0)
        probes, evidence = [Probe(), Probe()], {}
        with patch.object(surrender, "paired_query", side_effect=[[view(enabled=False), view()], campaigns]):
            self.assertFalse(surrender.answer_if_offered(probes, lambda: None, float("inf"), "continue-fighting", evidence))
        self.assertEqual([probe.commands for probe in probes], [[], []])
        self.assertNotIn("surrender_answers", evidence)

    def test_changed_or_foreign_box_gets_no_answer(self):
        for changed in (drawn(offer=9), drawn(control_revision=5), drawn(enabled=False),
                        view(box=box("Fight on?", ("YES", "NO"))), view(box=box(surrender.OFFER_TEXT, ("OK",)))):
            with self.subTest(changed=changed), self.assertRaises(surrender.MovementFailure):
                self.scenario(shown=changed)

    def test_cached_wrong_or_rejected_receipt_cannot_certify_an_answer(self):
        for changed in (dict(receipt(), action=8), dict(receipt(), decision=9), dict(receipt(), session=3),
                        dict(receipt(), outcome=6), dict(receipt(), native_detail=1)):
            with self.subTest(changed=changed), self.assertRaises(surrender.MovementFailure):
                self.scenario(result=changed)

    def test_malformed_ui_cannot_enable_input(self):
        missing = view(); del missing["box"]
        for changed in (view(armed=0), view(offer=0), missing, view(box=dict(box(), extra=1)),
                        view(box=dict(box(surrender.OFFER_TEXT, ("YES", "NO")), button_count=3)),
                        view(pending=True), view(enabled=1), view(extra=3)):
            with self.subTest(changed=changed), self.assertRaises(surrender.MovementFailure):
                surrender.validate(changed)
        value = view(); before = deepcopy(value)
        self.assertTrue(surrender.validate(value))
        self.assertEqual(value, before)


if __name__ == "__main__":
    unittest.main()
