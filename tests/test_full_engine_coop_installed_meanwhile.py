from copy import deepcopy
import unittest
from unittest.mock import patch

import full_engine_coop_installed_meanwhile as meanwhile
from test_full_engine_coop_installed_hiring_restore import snapshot


SCENE = "Meanwhile..... The Queen learns of your first battle. Co-op skips the scene; its effects still apply."


def box(text="", labels=()):
    """Stock's message box as the client reports it (11.24, 11.25)."""
    names = list(labels) + ["", ""]
    shown = bool(text)
    return dict(shown=shown, rect=[558, 347, 249, 73] if shown else [0, 0, 0, 0],
                button_count=len(labels) if shown else 0, button=[652, 390, 60, 20] if shown else [0, 0, 0, 0],
                button_no=[0, 0, 0, 0], pressed=-1, text=text, label=names[0], label_no=names[1])


def view(**changes):
    return dict(dict(request=1, kind="meanwhile_ui", ready=True, session=2, control_revision=4,
                     groups_revision=3, notice=8, scene=1, enabled=True, pending=False, box=box()), **changes)


def drawn(**changes):
    return view(box=box(SCENE, ("Skip",)), **changes)


def feedback(result=None):
    return dict(request=2, kind="campaign_ui", ready=False, action_pending=False, time_pending=False,
                action_result=result, time_result=None)


def receipt():
    return dict(request_id=2, action=10, session=2, control_revision=4, groups_revision=3,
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


class MeanwhileTests(unittest.TestCase):
    def test_native_pause_can_precede_coherent_scene_without_sending_input(self):
        not_ready = dict(request=1, kind="meanwhile_ui", ready=False)
        probes, evidence = [Probe(), Probe()], {}
        observations = [[not_ready, not_ready], [view(), not_ready],
                        [view(), dict(view(), control_revision=3)], [view(), view()]]
        with patch.object(meanwhile, "paired_query", side_effect=observations) as query, \
                patch.object(meanwhile.time, "sleep"):
            result = meanwhile.wait_first_battle(probes, lambda: None, float("inf"), evidence)
        self.assertEqual(query.call_count, 4)
        self.assertEqual(result, [view(), view()])
        self.assertEqual(evidence["meanwhile_last_ui"], result)
        self.assertFalse(any(probe.commands for probe in probes))

    def test_missing_scene_expires_without_sending_input(self):
        not_ready = dict(request=1, kind="meanwhile_ui", ready=False)
        probes, evidence = [Probe(), Probe()], {}
        with patch.object(meanwhile, "paired_query", return_value=[not_ready, not_ready]), \
                patch.object(meanwhile.time, "monotonic", side_effect=[1, 3]), \
                patch.object(meanwhile.time, "sleep"), self.assertRaisesRegex(meanwhile.MovementFailure, "did not become coherent"):
            meanwhile.wait_first_battle(probes, lambda: None, 2, evidence)
        self.assertEqual(evidence["meanwhile_last_ui"], [not_ready, not_ready])
        self.assertFalse(any(probe.commands for probe in probes))

    def scenario(self, shown=None, result=None):
        values = [view(), view()]
        campaigns = snapshot()["campaign"]
        for index, value in enumerate(campaigns):
            value.update(session=2, phase=2, pause_locked=True, time_control_revision=4, paused=True, compression_active=False,
                         local_leader=index == 0)
        probes = [Probe(), Probe()]
        evidence = {}
        with patch.object(meanwhile, "paired_query", side_effect=[values, campaigns]), \
                patch.object(meanwhile, "query", side_effect=[feedback(), shown or drawn(), feedback(result or receipt())]):
            meanwhile.skip_first_battle(probes, lambda: None, float("inf"), evidence)
        return probes, evidence

    def test_nonleader_answers_stocks_box_with_one_key_and_exact_native_receipt(self):
        probes, evidence = self.scenario()
        self.assertEqual(probes[0].commands, [])
        self.assertEqual(probes[1].commands, [("MEANWHILE_INPUT", 2, 4, 3, 8, 1)])
        result = evidence["meanwhile_skips"][0]
        self.assertTrue(result["applied"] and result["nonleader"])
        self.assertEqual(result["receipt"], receipt())
        self.assertEqual(result["box"], drawn()["box"])
        self.assertEqual(len(result["inputs"]), 1)

    def test_wrong_native_outcome_or_sector_never_gets_acknowledged(self):
        for changed in (dict(view(), scene=2), dict(view(), scene=3), dict(view(), scene=17)):
            probes = [Probe(), Probe()]
            with patch.object(meanwhile, "paired_query", return_value=[changed, changed]), self.assertRaises(meanwhile.MovementFailure):
                meanwhile.skip_first_battle(probes, lambda: None, float("inf"), {})
            self.assertFalse(any(probe.commands for probe in probes))

    def test_changed_or_foreign_box_gets_no_answer(self):
        for changed in (drawn(notice=9), drawn(control_revision=5), drawn(enabled=False),
                        view(box=box("Meanwhile..... Drassen liberated.", ("Skip",))), view(box=box(SCENE, ("OK",))),
                        view(box=box(SCENE, ("YES", "NO")))):
            with self.subTest(changed=changed), self.assertRaises(meanwhile.MovementFailure):
                self.scenario(shown=changed)

    def test_cached_wrong_or_rejected_receipt_cannot_certify_an_answer(self):
        for changed in (dict(receipt(), action=8), dict(receipt(), decision=9), dict(receipt(), session=3),
                        dict(receipt(), outcome=6), dict(receipt(), native_detail=1)):
            with self.subTest(changed=changed), self.assertRaises(meanwhile.MovementFailure):
                self.scenario(result=changed)

    def test_malformed_ui_cannot_enable_input(self):
        missing = view(); del missing["box"]
        for changed in (view(armed=0), view(notice=0), missing, view(box=dict(box(), extra=1)),
                        view(box=dict(box(SCENE, ("Skip",)), button_count=0)), view(box=dict(box(), text=None)),
                        view(pending=True), view(enabled=1), view(extra=3)):
            with self.subTest(changed=changed), self.assertRaises(meanwhile.MovementFailure):
                meanwhile.validate(changed)
        value = view(); before = deepcopy(value)
        self.assertTrue(meanwhile.validate(value))
        self.assertEqual(value, before)


if __name__ == "__main__":
    unittest.main()
