"""Hideout crash-resume probe helpers."""
import unittest

import full_engine_coop_installed_hideout_resume as resume


class HideoutResumeProbeTests(unittest.TestCase):
    def test_surface_reports_parse_in_log_order(self):
        text = ("x\n[co-op entry test] hideout surface world=2 entry=7887 crate-at-entry=1 crate-at-final=0 trapdoor=0\n"
                "[dedicated] something else\n"
                "[co-op entry test] hideout surface world=4 entry=7887 crate-at-entry=0 crate-at-final=1 trapdoor=1\n")
        reports = resume.parse_surfaces(text)
        self.assertEqual([report["world"] for report in reports], [2, 4])
        self.assertEqual(reports[0]["entry"], 7887)
        self.assertEqual(resume.surface_state(reports[0]), resume.COVERED)
        self.assertEqual(resume.surface_state(reports[1]), resume.OPENED)
        self.assertEqual(resume.parse_surfaces("nothing here"), [])

    def test_the_two_surfaces_differ_in_every_field(self):
        # A partial replay (say, the trapdoor shown but the crate still on it)
        # matches neither state.
        self.assertTrue(all(resume.COVERED[key] != resume.OPENED[key] for key in resume.OPENED))
        partial = {"crate_at_entry": True, "crate_at_final": False, "trapdoor": True}
        self.assertNotIn(partial, (resume.COVERED, resume.OPENED))

    def test_arguments_bound_the_timeout(self):
        self.assertEqual(resume.parse_arguments(["--timeout-seconds", "60"]).timeout_seconds, 60)
        with self.assertRaises(SystemExit):
            resume.parse_arguments(["--timeout-seconds", "0"])


if __name__ == "__main__":
    unittest.main()
