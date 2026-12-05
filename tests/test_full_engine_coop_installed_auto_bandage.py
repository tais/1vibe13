"""Auto-bandage probe helpers: the test host's wound reports, the server's
session lines and the stock text the probe expects."""
from pathlib import Path
import unittest

import full_engine_coop_installed_auto_bandage as bandage

ROOT = Path(__file__).resolve().parents[1]
RUNTIME = ROOT / "Ja2" / "DedicatedCoopRuntime.cpp"
ENTRY = ROOT / "tests" / "full_engine_coop_installed_entry.cpp"
ENGLISH = ROOT / "i18n" / "_EnglishText.cpp"


class AutoBandageProbeTests(unittest.TestCase):
    def test_wounds_are_read_in_order_with_their_numbers(self):
        text = "\n".join([
            "[co-op entry test] wounded: actor=1:2; health=58; bleeding=15; kit=201",
            "[dedicated] auto-bandage started at 10 seconds",
            "[co-op entry test] wounded: actor=0:1; health=56; bleeding=-3; kit=201"])
        self.assertEqual(bandage.wounds(text), [((1, 2), 58, 15, 201), ((0, 1), 56, -3, 201)])

    def test_sessions_pair_starts_and_ends_in_order(self):
        text = "\n".join([
            "[dedicated] auto-bandage started at 111608 seconds",
            "[dedicated] auto-bandage ended (complete) at 111673 seconds",
            "[dedicated] auto-bandage started at 111680 seconds",
            "[dedicated] auto-bandage ended (stopped) at 111685 seconds"])
        self.assertEqual(bandage.sessions(text), ([111608, 111680], [("complete", 111673), ("stopped", 111685)]))
        self.assertEqual(bandage.sessions(""), ([], []))

    def test_both_clients_must_agree_on_the_bleeding(self):
        def state(value):
            return {"actors": [{"slot": 1, "inc": 2, "pose": 1, "bleeding": value}]}
        self.assertEqual(bandage.bleeding([state(7), state(7)], (1, 2)), 7)
        self.assertIsNone(bandage.bleeding([state(7), state(6)], (1, 2)))

    def test_the_server_and_host_print_the_lines_the_probe_waits_for(self):
        runtime = RUNTIME.read_text(encoding="utf-8")
        self.assertIn('"[dedicated] auto-bandage started at %u seconds\\n"', runtime)
        self.assertIn('"[dedicated] auto-bandage ended (%s) at %u seconds\\n"', runtime)
        for why in ("gone", "unsecured", "stopped", "stalled", "complete"):
            self.assertIn(f'"{why}"', runtime)
        self.assertIn('"[co-op entry test] wounded: actor=%u:%u; health=%d; bleeding=%d; kit=%u\\n"',
                      ENTRY.read_text(encoding="utf-8"))

    def test_the_refusal_text_is_stocks_own(self):
        self.assertIn(f'L"{bandage.NOT_NEEDED_TEXT}"', ENGLISH.read_text(encoding="utf-8", errors="replace"))

    def test_the_server_frame_cap_is_bounded(self):
        self.assertEqual(bandage.parse_arguments([]).server_max_fps, 10)
        for value in ("1", "61"):
            with self.subTest(value=value), self.assertRaises(SystemExit):
                import contextlib
                import io
                with contextlib.redirect_stderr(io.StringIO()):
                    bandage.parse_arguments(["--server-max-fps", value])


if __name__ == "__main__":
    unittest.main()
