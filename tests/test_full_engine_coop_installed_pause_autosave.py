"""Pause-autosave probe helpers."""
from pathlib import Path
import unittest

import full_engine_coop_installed_pause_autosave as autosave

ROOT = Path(__file__).resolve().parents[1]


class PauseAutosaveProbeTests(unittest.TestCase):
    def test_server_lines_are_read_in_order(self):
        text = ("[dedicated] pause autosave not due: 12 s since the last save\nnoise\n"
                "[dedicated] pause autosave committed at world minute 2071; clients reconnect\n"
                "[dedicated] pause autosave not due: 3 s since the last save\n")
        self.assertEqual(autosave.autosaves(text), ([12, 3], [2071]))
        self.assertEqual(autosave.autosaves(""), ([], []))

    def test_the_server_prints_the_lines_the_probe_reads(self):
        runtime = (ROOT / "Ja2" / "DedicatedCoopRuntime.cpp").read_text(encoding="utf-8")
        self.assertIn('"[dedicated] pause autosave not due: %lld s since the last save\\n"', runtime)
        self.assertIn('"[dedicated] pause autosave committed at world minute %u; clients reconnect\\n"', runtime)
        self.assertIn('"[dedicated] pause autosave skipped: %s\\n"', runtime)
        options = (ROOT / "Ja2" / "DedicatedServerOptions.cpp").read_text(encoding="utf-8")
        self.assertIn("constexpr std::uint32_t MinimumAutosaveSeconds = 60;", options)
        self.assertEqual(autosave.AUTOSAVE_OPTION, "--checkpoint-autosave-seconds=60")

    def test_only_this_probe_shortens_the_autosave_interval(self):
        from full_engine_coop_installed_process_smoke import server_command
        command = server_command(Path("/x/entry"), Path("/x/state"), 60123, "new")
        self.assertFalse(any(part.startswith("--checkpoint-autosave-seconds") for part in command))

    def test_every_probe_guard_counts_the_autosave_reconnect(self):
        import full_engine_coop_installed_campaign as campaign
        self.assertTrue(autosave.SAVED.pattern.startswith(campaign.PAUSE_AUTOSAVE_MARKER.replace("[", "\\[")
                                                           .replace("]", "\\]")))
        source = (ROOT / "tests" / "full_engine_coop_installed_campaign.py").read_text(encoding="utf-8")
        self.assertIn("planned = planned_reconnects + log_text(server).count(PAUSE_AUTOSAVE_MARKER)", source)

    def test_exactly_one_leader(self):
        self.assertEqual(autosave.leader_index([{"local_leader": False}, {"local_leader": True}]), 1)
        self.assertIsNone(autosave.leader_index([{"local_leader": True}, {"local_leader": True}]))
        self.assertIsNone(autosave.leader_index([{"local_leader": False}, {"local_leader": False}]))


if __name__ == "__main__":
    unittest.main()
