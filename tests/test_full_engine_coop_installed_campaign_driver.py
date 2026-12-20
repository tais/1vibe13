"""Campaign driver helpers."""
import contextlib
import io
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
        main = source.index("def main(")
        positions = [source.index(fragment, main) for fragment in order]
        self.assertEqual(positions, sorted(positions))

    def test_the_militia_summary_counts_what_stocks_menu_offered(self):
        # The run of 2026-12-09: stock's menu offered Train to one of five mercs, who trained.
        result = {"members": 5, "applied": 1, "not_offered": 4}
        self.assertEqual(driver.militia_step(result),
                         "Drassen militia: 1 of 5 members trained, 4 not offered by stock's menu")

    def test_the_soak_goes_on_from_the_counterattack(self):
        self.assertEqual(driver.parse_arguments(["--counterattack", "--days", "6"]).days, 6)
        for argv in (["--days", "6"], ["--counterattack", "--days", "15"], ["--counterattack", "--days", "-1"]):
            with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
                driver.parse_arguments(argv)
        source = (ROOT / "tests" / "full_engine_coop_installed_campaign_driver.py").read_text(encoding="utf-8")
        self.assertLess(source.index("counterattack_leg(leg, args.leg_seconds)"),
                        source.index("soak_leg(leg, args.leg_seconds * args.days, args.days)"))

    def test_onward_names_sectors_as_the_map_does(self):
        self.assertEqual(driver.parse_arguments(["--counterattack", "--onward", "F8 h13"]).onward, [[8, 6], [13, 8]])
        for argv in (["--onward", "F8"], ["--counterattack", "--onward", "Q1"], ["--counterattack", "--onward", "F17"]):
            with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
                driver.parse_arguments(argv)

    def test_resume_starts_again_from_the_save_and_compares_what_it_kept(self):
        self.assertTrue(driver.parse_arguments(["--resume"]).resume)
        source = (ROOT / "tests" / "full_engine_coop_installed_campaign_driver.py").read_text(encoding="utf-8")
        main = source.index("def main(")
        positions = [source.index(fragment, main) for fragment in (
            "if args.resume else None)", "supervisor.stop(server, expected_exit=0", "evidence[\"clean_stop\"] = True",
            "resume_and_go_on(supervisor, run, fixture")]
        self.assertEqual(positions, sorted(positions))
        snapshot = {"groups": [{"groups": [{"x": 13, "y": 4, "z": 0, "between": False, "slot": 9, "inc": 3,
                                            "members": [{"profile": 7, "slot": 2}, {"profile": 3, "slot": 1}]}]}]}
        other = {"groups": [{"groups": [{"x": 13, "y": 4, "z": 0, "between": False, "slot": 4, "inc": 1,
                                         "members": [{"profile": 3, "slot": 5}, {"profile": 7, "slot": 6}]}]}]}
        self.assertEqual(driver.squads(snapshot), driver.squads(other))  # handles are a process's own

    def test_the_finale_ends_a_trip_to_the_palace(self):
        self.assertEqual(driver.parse_arguments(["--counterattack", "--onward", "N4 P3", "--finale"]).onward[-1], [3, 16])
        for wrong in (["--finale"], ["--counterattack", "--onward", "N4", "--finale"],
                      ["--counterattack", "--onward", "P3", "--finale", "--resume"]):
            with self.subTest(wrong=wrong), self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
                driver.parse_arguments(wrong)

    def test_tough_is_for_fought_battles(self):
        self.assertTrue(driver.parse_arguments(["--fight-battles", "4", "--tough"]).tough)
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            driver.parse_arguments(["--tough"])
        source = (ROOT / "tests" / "full_engine_coop_installed_campaign_driver.py").read_text(encoding="utf-8")
        self.assertEqual(source.count('**({"JA2_COOP_ENTRY_TOUGH": "1"} if'), 2)  # the first server and the resumed one

    def test_the_soak_stops_on_a_decision_it_does_not_answer(self):
        # A wall is what the soak looks for: anything but a battle stops it with what it was.
        source = (ROOT / "tests" / "full_engine_coop_installed_drassen_leg.py").read_text(encoding="utf-8")
        soak = source[source.index("def soak_leg("):source.index("def acknowledge_notice(")]
        self.assertIn('raise SmokeFailure(f"a decision the soak does not answer', soak)
        self.assertLess(soak.index("arrival[\"kind\"] != BATTLE_DECISION"), soak.index("leg.enter_battle(arrival"))


if __name__ == "__main__":
    unittest.main()
