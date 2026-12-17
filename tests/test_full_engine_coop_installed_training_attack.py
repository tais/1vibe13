"""Training-attack probe helpers (wall 1: the army attacks a merc on assignment)."""
import contextlib
import io
import unittest

import full_engine_coop_installed_training_attack as attack

SEEDED = ("[co-op entry test] trainer attack seeded: mode={mode}; trainer=2:3; group=31:40 ({mercs} mercs); minute=1860")
OUT = "[co-op entry test] trainer attackers set out: group=90; attackers=3; arrival=1982; minute=1980"
ASKED = ("[dedicated] campaign arrival decision pending: id=1; kind={kind}; group=90:86; sector=13,4,0; time=118920; "
         "campaign paused; awaiting an explicit player decision")


BEHIND = "13,4>13,3"  # the army on its way from D13 to C13


def trainer(assignment, minute, sector="13,4", between=0, percent=3, paid=1, enemy=0, army="0,0>0,0"):
    return (f"[co-op entry test] trainer: assignment={assignment}; group=33; sector={sector}; between={between}; "
            f"percent={percent}; paid={paid}; enemy-held={enemy}; army={army}; minute={minute}")


def log(answer="enter", kind="battle", percent=3, paid=1, asked=48, joined=1, last=None, extra=""):
    lines = [SEEDED.format(mode="squad" if answer == "enter" else "alone", mercs=2 if answer == "enter" else 1),
             trainer(1, 1860, percent=0, paid=0), trainer(48, 1860, percent=0), trainer(48, 1980, percent=percent, paid=paid), OUT,
             ASKED.format(kind=kind), extra, trainer(asked, 1982, army="13,4>0,0")]
    if answer == "enter":
        lines += [trainer(joined, 1982), last or trainer(48, 1990)]
    else:
        lines += [trainer(joined, 1982, between=1), last or trainer(1, 2060, sector="13,3", army=BEHIND)]
    return "\n".join(lines) + "\n"


def group(**change):
    value = {"members": [{"slot": 2, "inc": 3, "assignment": 1}], "between": True, "x": 13, "y": 4, "z": 0, "next_x": 13, "next_y": 3,
             "traverse_minutes": 78, "arrival_minutes": 2060}
    value.update(change)
    return value


class TrainingAttackProbeTests(unittest.TestCase):
    def test_arguments(self):
        self.assertEqual(attack.parse_arguments([]).answer, "enter")
        self.assertTrue(attack.parse_arguments(["--answer", "retreat", "--stop-while-talking"]).stop_while_talking)
        for argv in (["--answer", "autoresolve"], ["--timeout-seconds", "0"], ["--stop-while-talking"]):
            with self.subTest(argv=argv), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                attack.parse_arguments(argv)

    def test_the_battle_interrupts_a_paid_training_that_goes_on_after_it(self):
        self.assertEqual(attack.log_problems("enter", log()), [])
        for change in ({"kind": "coordinate-attack"}, {"percent": 0}, {"paid": 0}, {"asked": 1}, {"joined": 48}, {"last": trainer(1, 1990)},
                       {"last": trainer(48, 1990, percent=0)}, {"last": trainer(48, 1990, paid=0)}, {"last": trainer(48, 1990, enemy=1)},
                       {"extra": "[dedicated] native pre-battle remains pending: id=1; reason=native context not supported or changed"}):
            with self.subTest(change=change):
                self.assertTrue(attack.log_problems("enter", log(**change)))
        self.assertTrue(attack.log_problems("enter", ""))

    def test_the_retreat_ends_in_c13_with_the_army_behind(self):
        self.assertEqual(attack.log_problems("retreat", log("retreat")), [])
        for last in (trainer(1, 2060, sector="13,4", army=BEHIND), trainer(48, 2060, sector="13,3", army=BEHIND),
                     trainer(1, 2060, sector="13,3", army="13,4>0,0"), trainer(1, 2060, sector="13,3"),
                     trainer(1, 2060, sector="13,3", between=1, army=BEHIND)):
            with self.subTest(last=last):
                self.assertTrue(attack.log_problems("retreat", log("retreat", last=last)))

    def test_the_retreating_trainer_walks_alone_to_c13_from_now(self):
        self.assertEqual(attack.retreat_problems(group(), [2, 3], 1982 * 60), [])
        for change in ({"between": False}, {"next_y": 5}, {"arrival_minutes": 2061}, {"traverse_minutes": 0},
                       {"members": [{"slot": 2, "inc": 3, "assignment": 48}]}, {"members": [{"slot": 0, "inc": 1, "assignment": 1}]}):
            with self.subTest(change=change):
                self.assertTrue(attack.retreat_problems(group(**change), [2, 3], 1982 * 60))

    def test_a_stop_during_a_line_waits_once_and_goes_on(self):
        waits, goes = attack.LINE_STOP
        self.assertEqual(attack.line_stop_problems(f"{waits}\n{goes}\n"), [])
        for text in ("", waits, goes, f"{goes}\n{waits}\n", f"{waits}\n{waits}\n{goes}\n"):
            with self.subTest(text=text):
                self.assertTrue(attack.line_stop_problems(text))

    def test_the_group_of_a_merc(self):
        snapshot = {"groups": [{"groups": [dict(group(), slot=33, inc=41)]}]}
        self.assertEqual(attack.group_of(snapshot, [2, 3]), [33, 41])
        self.assertIsNone(attack.group_of(snapshot, [0, 1]))


if __name__ == "__main__":
    unittest.main()
