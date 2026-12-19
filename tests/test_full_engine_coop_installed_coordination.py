"""Coordination probe helpers (wall 2)."""
import contextlib
import io
import unittest

import full_engine_coop_installed_coordination as coordination

SEEDED = ("[co-op entry test] coordination seeded: mode={mode}; first=30:31 (2 mercs); second=31:32 (2 mercs); "
          "militia_a9={militia}; enemies_b9=10; minute=1860")
ASKED = ("[dedicated] campaign arrival decision pending: id={id}; kind={kind}; group=30:31; sector=9,2,0; time={time}; "
         "campaign paused; awaiting an explicit player decision")
PLANNED = ("[dedicated] coordinated arrival planned: id=1; sector=9,2; group={group}; mercs=2; from=9,1; others={others}; "
           "minute={minute}; now=1949")
DECLINED = "[dedicated] coordinated arrival declined: id=1; sector=9,2; group=30:31; battle={battle}"


def together(group="30:31", others=1, minute=1960, battles=1, questions=1):
    lines = [SEEDED.format(mode="together", militia=0)]
    lines += [ASKED.format(id=1, kind="coordinate-attack", time=116940)] * questions
    lines.append(PLANNED.format(group=group, others=others, minute=minute))
    lines += [ASKED.format(id=2, kind="battle", time=117600)] * battles
    return "\n".join(lines) + "\n"


def alone(militia=6, battle=2, extra=""):
    return "\n".join([SEEDED.format(mode="alone", militia=militia), ASKED.format(id=1, kind="coordinate-attack", time=116940),
                      DECLINED.format(battle=battle), ASKED.format(id=2, kind="battle", time=116940), extra]) + "\n"


class CoordinationProbeTests(unittest.TestCase):
    def test_resume_needs_the_answer_that_makes_a_squad_wait(self):
        self.assertEqual(coordination.parse_arguments([]).answer, "together")
        self.assertTrue(coordination.parse_arguments(["--resume-while-waiting"]).resume_while_waiting)
        self.assertTrue(coordination.parse_arguments(["--answer", "alone", "--resume-while-asked"]).resume_while_asked)
        for argv in (["--answer", "alone", "--resume-while-waiting"], ["--resume-while-waiting", "--resume-while-asked"],
                     ["--timeout-seconds", "0"], ["--answer", "maybe"]):
            with self.subTest(argv=argv), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                coordination.parse_arguments(argv)

    def test_overdue_is_a_stop_while_the_squads_wait(self):
        args = coordination.parse_arguments(["--resume-while-waiting", "--overdue"])
        self.assertTrue(args.overdue and args.resume_while_waiting)
        for argv in (["--overdue"], ["--answer", "alone", "--overdue"], ["--resume-while-asked", "--overdue"]):
            with self.subTest(argv=argv), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                coordination.parse_arguments(argv)
        line = "[co-op entry test] road arrival overdue: groups=2; arrival=1960; minute=1955->1963"
        self.assertEqual(coordination.records(coordination.ROAD_OVERDUE, line),
                         [{"groups": 2, "arrival": 1960, "before": 1955, "after": 1963}])

    def test_the_question_is_stocks_text_with_yes_and_no(self):
        box = {"text": coordination.QUESTION, "message_shown": True, "message": "", "button_count": 2, "label": "YES", "label_no": "NO"}
        self.assertTrue(coordination.question_shown(box))
        for change in ({"text": "Call reinforcements to Omerta from adjacent sectors?"}, {"message_shown": False},
                       {"message": "a menu's own"}, {"button_count": 1}, {"label_no": "YES"}):
            with self.subTest(change=change):
                self.assertFalse(coordination.question_shown(dict(box, **change)))
        self.assertFalse(coordination.question_shown(None))

    def test_a_waiting_squad_is_on_the_road_to_the_shared_minute(self):
        group = {"between": True, "x": 9, "y": 1, "z": 0, "next_x": 9, "next_y": 2, "arrival_minutes": 1960, "traverse_minutes": 0}
        self.assertEqual(coordination.waiting_problems(group, 1960), [])
        for change in ({"between": False}, {"x": 9, "y": 2}, {"next_y": 1}, {"arrival_minutes": 1949}, {"traverse_minutes": 11}):
            with self.subTest(change=change):
                self.assertEqual(len(coordination.waiting_problems(dict(group, **change), 1960)), 1)

    def test_a_question_asked_again_after_a_resume_is_answered_once_for_the_squads_new_identity(self):
        before = SEEDED.format(mode="together", militia=6) + "\n" + ASKED.format(id=1, kind="coordinate-attack", time=116940) + "\n"
        after = together(group="30:40").split("\n", 1)[1]
        self.assertEqual(coordination.answer_problems("together", after, before, [30, 40]), [])
        self.assertTrue(coordination.answer_problems("together", after, before))
        self.assertTrue(coordination.answer_problems("together", after, before, [30, 31]))

    def test_together_needs_one_plan_for_the_first_squad_and_one_battle(self):
        self.assertEqual(coordination.answer_problems("together", together()), [])
        self.assertEqual(coordination.answer_problems("together", ASKED.format(id=3, kind="battle", time=117600) + "\n",
                                                      together(battles=0)), [])
        for wrong in (together(group="31:32"), together(others=0), together(minute=1949), together(battles=0),
                      together(questions=2), together() + PLANNED.format(group="30:31", others=1, minute=1960),
                      together() + "[dedicated] final co-op checkpoint failed: x\n", alone(), ""):
            with self.subTest(wrong=wrong[-160:]):
                self.assertNotEqual(coordination.answer_problems("together", wrong), [])

    def test_alone_needs_the_battle_without_the_militia_question(self):
        self.assertEqual(coordination.answer_problems("alone", alone()), [])
        asked = "[dedicated] native pre-battle remains pending: id=2; reason=militia reinforcement decision required"
        for wrong in (alone(extra=asked), alone(militia=0), alone(battle=1), together()):
            with self.subTest(wrong=wrong[-160:]):
                self.assertNotEqual(coordination.answer_problems("alone", wrong), [])

    def test_the_leader_restarts_a_clock_that_only_stock_stopped(self):
        campaign = {"compression_active": False, "paused": False, "pause_locked": False, "arrival": {"decision": 0}}
        self.assertTrue(coordination.clock_stopped(campaign))
        for change in ({"compression_active": True}, {"paused": True}, {"pause_locked": True}, {"arrival": {"decision": 3}}):
            with self.subTest(change=change):
                self.assertFalse(coordination.clock_stopped({**campaign, **change}))

    def test_the_stop_waits_for_the_last_line_said(self):
        line = "[co-op talk test] panel=0 dialogue={} queue-empty={} engaged=0 paused=1 char=0 quote=\n"
        self.assertFalse(coordination.talking(""))
        self.assertFalse(coordination.talking(line.format(1, 1) + line.format(0, 1)))
        self.assertTrue(coordination.talking(line.format(0, 1) + line.format(1, 1)))
        self.assertTrue(coordination.talking(line.format(0, 0)))


if __name__ == "__main__":
    unittest.main()
