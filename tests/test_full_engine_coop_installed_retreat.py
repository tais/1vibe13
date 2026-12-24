"""Retreat probe helpers: the lines of the test host and the server, and the menu."""
from pathlib import Path
import unittest

import full_engine_coop_installed_retreat as retreat
from full_engine_coop_installed_process_smoke import SmokeFailure

ROOT = Path(__file__).resolve().parents[1]
LOG = """noise
[co-op entry test] retreat seeded: mode=split; enemies=4; combat=1; turns=1; squad=1; 0:5 grid=100 life=80 squad=1; 2:7 grid=101 life=70 squad=1; 1:6 grid=102 life=10 squad=1; 3:8 grid=50 life=90 squad=21; minute=1895
[dedicated] retreat accepted to (10,1) across edge 2, 5 minute(s), 2 mercs, 1 down
[dedicated] retreat to (10,1): result=1; mercs=2; stay standing=1 down=1 militia=0
[co-op entry test] retreat under way: loaded=1; enemies=4; held=1; between=1; retreated=1; minute=1900
"""


class FakeProbe:
    def __init__(self, answer):
        self.answer = answer

    def send(self, verb):
        self.verb = verb
        return 1

    def receive(self, request, kind, deadline, guard):
        return self.answer


class RetreatProbeTests(unittest.TestCase):
    def test_host_lines(self):
        seeded = retreat.parse_seeded(LOG)
        self.assertEqual((seeded["mode"], seeded["enemies"], seeded["combat"], seeded["turns"], seeded["squad"]),
                         ("split", 4, True, True, 1))
        self.assertEqual([merc["id"] for merc in seeded["mercs"]], [(0, 5), (2, 7), (1, 6), (3, 8)])
        self.assertEqual(seeded["mercs"][2], {"id": (1, 6), "grid": 102, "life": 10, "squad": 1})
        self.assertEqual(seeded["minute"], 1895)
        self.assertIsNone(retreat.parse_seeded("noise"))
        self.assertEqual(retreat.parse_report(LOG, "under way"),
                         {"loaded": True, "enemies": 4, "held": True, "between": True, "retreated": 1, "minute": 1900})
        self.assertIsNone(retreat.parse_report(LOG, "over"))

    def test_server_lines(self):
        self.assertEqual(retreat.parse_numbers(retreat.ACCEPTED, LOG), [(10, 1, 2, 5, 2, 1)])
        self.assertEqual(retreat.parse_numbers(retreat.LEFT, LOG), [(10, 1, 1, 2, 1, 1, 0)])
        runtime = (ROOT / "Ja2" / "DedicatedCoopRuntime.cpp").read_text(encoding="utf-8")
        self.assertIn('"[dedicated] retreat accepted to (%u,%u) across edge %u, %u minute(s), %zu mercs, %zu down\\n"', runtime)
        self.assertIn('"[dedicated] retreat to (%u,%u): result=%u; mercs=%zu; stay standing=%zu down=%zu militia=%zu\\n"', runtime)
        self.assertIn(retreat.ABANDONED, runtime)

    def test_the_menu_promises_the_map_only_when_nobody_stays(self):
        self.assertEqual(retreat.menu_options(True)[2], ["Go to Map", True, False])
        self.assertEqual(retreat.menu_options(False)[2], ["Go to Map", False, False])

    def test_what_the_screen_reports(self):
        ready = {key: 1 for key in retreat.UI_KEYS} | {"ready": True, "battle": 9}
        self.assertEqual(retreat.retreat_ui(FakeProbe(ready), 0, None), ready)
        closed = {"request": 1, "kind": "retreat_ui", "ready": False}
        self.assertEqual(retreat.retreat_ui(FakeProbe(closed), 0, None), closed)
        for wrong in ({key: 1 for key in retreat.UI_KEYS} | {"ready": True}, closed | {"battle": 9}):
            with self.assertRaises(SmokeFailure):
                retreat.retreat_ui(FakeProbe(wrong), 0, None)

    def test_the_way_out(self):
        group = {"between": True, "x": 9, "y": 1, "next_x": 10, "next_y": 1}
        self.assertTrue(retreat.on_the_road(group))
        self.assertFalse(retreat.on_the_road(group | {"between": False}))
        self.assertFalse(retreat.on_the_road(group | {"next_x": 8}))

    def test_arguments(self):
        self.assertEqual(retreat.parse_arguments([]).mode, "all")
        self.assertEqual({sum(share) for share in retreat.SHARES.values()}, {4})
        for wrong in (["--mode", "none"], ["--timeout-seconds", "0"]):
            with self.assertRaises(SystemExit):
                retreat.parse_arguments(wrong)


if __name__ == "__main__":
    unittest.main()
