"""Sector-save probe helpers."""
from pathlib import Path
import unittest

import full_engine_coop_installed_sector_save as sector

ROOT = Path(__file__).resolve().parents[1]


class SectorSaveProbeTests(unittest.TestCase):
    def test_server_lines_are_read_in_order(self):
        text = ("[dedicated] autosave committed at world minute 2071; everybody plays on\nnoise\n"
                "[dedicated] autosave committed at world minute 2075; everybody plays on\n")
        self.assertEqual(sector.autosaves(text), [2071, 2075])
        self.assertEqual(sector.autosaves(""), [])

    def test_the_server_prints_the_lines_the_probe_reads(self):
        runtime = (ROOT / "Ja2" / "DedicatedCoopRuntime.cpp").read_text(encoding="utf-8")
        self.assertIn('"[dedicated] autosave committed at world minute %u; everybody plays on\\n"', runtime)
        for marker in sector.RESUMED:
            self.assertIn(marker, runtime)
        client = (ROOT / "Ja2" / "FullEngineCoopClientRuntime.cpp").read_text(encoding="utf-8")
        self.assertIn(sector.RECONNECTING, client)
        options = (ROOT / "Ja2" / "DedicatedServerOptions.cpp").read_text(encoding="utf-8")
        self.assertIn("constexpr std::uint32_t MinimumAutosaveSeconds = 60;", options)
        self.assertEqual(sector.AUTOSAVE_OPTION, "--checkpoint-autosave-seconds=60")

    def test_only_the_players_mercs_are_compared(self):
        actor = {"slot": 1, "grid": 500, "life": 80, "team": 0, "active": True, "in_sector": True}
        state = {"actors": [actor, dict(actor, slot=2, in_sector=False), dict(actor, slot=30, team=4)]}
        self.assertEqual(sector.own_mercs(state), {1: (500, 80)})


if __name__ == "__main__":
    unittest.main()
