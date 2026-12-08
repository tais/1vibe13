"""Campaign driver helpers."""
from pathlib import Path
import unittest

import full_engine_coop_installed_campaign_driver as driver

ROOT = Path(__file__).resolve().parents[1]


class CampaignDriverTests(unittest.TestCase):
    def test_the_drassen_leg_adopts_omertas_planned_reconnects(self):
        # militia_in_omerta ends with this guard; the Drassen leg goes on from it.
        source = (ROOT / "tests" / "full_engine_coop_installed_npc_dialogue.py").read_text(encoding="utf-8")
        self.assertIn(f"guard = qualification_guard(server, clients, planned_reconnects={driver.OMERTA_RECONNECTS})",
                      source)

    def test_the_driver_runs_the_legs_in_campaign_order(self):
        source = (ROOT / "tests" / "full_engine_coop_installed_campaign_driver.py").read_text(encoding="utf-8")
        order = ["seed_victory(run / \"server\", leg.settled(), leg.sequence)", "probes = omerta(leg, timeout,",
                 "leg.adopt(probes, OMERTA_RECONNECTS)", "drassen_leg(leg, args.leg_seconds)",
                 "evidence[\"drassen_militia\"] = drassen_militia_orders(leg, timeout, evidence)", "supervisor.stop(server, expected_exit=0"]
        positions = [source.index(fragment) for fragment in order]
        self.assertEqual(positions, sorted(positions))


if __name__ == "__main__":
    unittest.main()
