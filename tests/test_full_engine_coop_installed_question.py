"""Question probe helpers."""
import unittest

import full_engine_coop_installed_question as question
from full_engine_coop_installed_movement import MovementFailure

LOG = """noise
[co-op entry test] question 1 asked: profile=57; grid=14012; open=1; name=Fatima
[co-op entry test] question 1 closed: escorted=0; actor=160:12; squad=0
[co-op entry test] question 2 asked: profile=57; grid=14012; open=1; name=Fatima
[co-op entry test] question 2 closed: escorted=1; actor=6:19; squad=0
"""
BOX = {"shown": True, "rect": [1, 2, 3, 4], "button_count": 2, "button": [1, 2, 3, 4], "button_no": [5, 2, 3, 4], "pressed": -1,
       "text": "Escort Fatima?", "label": "YES", "label_no": "NO"}


def view(**changes):
    return dict(dict(request=1, kind="question_ui", ready=True, session=2, control_revision=4, groups_revision=3, question=8,
                     enabled=True, pending=False, box=BOX), **changes)


class QuestionProbeTests(unittest.TestCase):
    def test_host_lines(self):
        self.assertEqual(question.parse_asked(LOG, 1), {"profile": 57, "grid": 14012, "open": True, "name": "Fatima"})
        self.assertIsNone(question.parse_asked(LOG, 3))
        self.assertFalse(question.parse_closed(LOG, 1)["escorted"])
        self.assertEqual(question.parse_closed(LOG, 2), {"escorted": True, "actor": (6, 19), "squad": 0})

    def test_what_the_screen_shows(self):
        self.assertTrue(question.validate(view()))
        self.assertEqual(question.scope(view()), (2, 4, 3, 8))
        self.assertFalse(question.validate({"request": 1, "kind": "question_ui", "ready": False}))
        for wrong in (view(question=0), view(kind="surrender_ui"), view(pending=True), view(offer=1), view(box={})):
            with self.assertRaises(MovementFailure):
                question.validate(wrong)

    def test_arguments(self):
        self.assertEqual(question.parse_arguments([]).timeout_seconds, 240)
        with self.assertRaises(SystemExit):
            question.parse_arguments(["--timeout-seconds", "0"])


if __name__ == "__main__":
    unittest.main()
