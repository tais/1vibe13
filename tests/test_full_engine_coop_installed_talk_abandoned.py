"""Abandoned talk probe helpers."""
import unittest

import full_engine_coop_installed_talk_abandoned as talk


def record(done, friendly, shown=True):
    rows = [{"enabled": friendly} for _ in range(6)]
    return {"panel": {"shown": shown, "rows": rows, "done": {"enabled": done}}}


class AbandonedTalkProbeTests(unittest.TestCase):
    def test_what_a_panel_offers(self):
        self.assertEqual(talk.offers(record(True, True)), "answer")
        self.assertEqual(talk.offers(record(True, False)), "done")
        self.assertEqual(talk.offers(record(False, False)), "nothing")
        self.assertIsNone(talk.offers(record(True, True, shown=False)))
        self.assertIsNone(talk.offers({}))

    def test_arguments(self):
        self.assertEqual(talk.parse_arguments([]).timeout_seconds, 240)
        with self.assertRaises(SystemExit):
            talk.parse_arguments(["--timeout-seconds", "0"])


if __name__ == "__main__":
    unittest.main()
