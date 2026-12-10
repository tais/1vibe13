"""Wilderness notice probe helpers (S4c)."""
import time
import unittest
from unittest.mock import patch

import full_engine_coop_installed_campaign as campaign
import full_engine_coop_installed_wilderness_notice as notice
from full_engine_coop_installed_process_smoke import SmokeFailure


def drawn(text, labels, count):
    return {"message_shown": True, "message": 0, "button_count": count, "label": labels[0], "label_no": labels[1],
            "text": text, "message_rect": [200, 160, 240, 90], "button": [230, 220, 70, 20], "button_no": [310, 220, 70, 20]}


class MapProbe:
    def __init__(self, assign):
        self.assign = assign

    def send(self, *arguments):
        return 1

    def receive(self, request, kinds, deadline, guard):
        return {"kind": "map", "assign": self.assign}


def snapshot(**arrival):
    value = dict({"decision": 0, "kind": 0, "stage": 0, "x": 0, "y": 0, "final_destination": False}, **arrival)
    return {"campaign": [{"arrival": value}, {"arrival": value}]}


class WildernessNoticeProbeTests(unittest.TestCase):
    def box(self, assign, sector, end):
        with patch.object(campaign.time, "sleep"):
            return campaign.notice_box(MapProbe(assign), None, time.monotonic() + 5, sector, end, within=0.05)

    def test_box_reads_stock_text_squad_and_buttons(self):
        shown = self.box(drawn("Squad 1 has noticed someone in sector B9: Woods", ["Continue", "Stop"], 2), "B9", False)
        self.assertEqual(shown["squad"], "1")
        shown = self.box(drawn("Squad 1 has noticed someone in sector C9: Woods", ["OK", ""], 1), "C9", True)
        self.assertEqual(shown["label"], "OK")

    def test_box_refuses_other_buttons_sectors_and_texts(self):
        for assign, sector, end in (
                (drawn("Squad 1 has noticed someone in sector B9: Woods", ["OK", ""], 1), "B9", False),
                (drawn("Squad 1 has noticed someone in sector B9: Woods", ["Continue", "Stop"], 2), "B9", True),
                (drawn("Squad 1 has noticed someone in sector B9: Woods", ["Continue", "Stop"], 2), "C9", False),
                (drawn("Call reinforcements to B9: Woods from adjacent sectors?", ["Yes", "No"], 2), "B9", False),
                (dict(drawn("Squad 1 has noticed someone in sector B9: Woods", ["Continue", "Stop"], 2),
                      message_shown=False), "B9", False)):
            with self.subTest(text=assign["text"], sector=sector, end=end), self.assertRaises(SmokeFailure):
                self.box(assign, sector, end)

    def test_notice_waits_for_a_newer_notice_in_the_sector(self):
        predicate = notice.notice_at([9, 2], False, previous=4)
        self.assertFalse(predicate(snapshot()))
        self.assertFalse(predicate(snapshot(decision=4, kind=1, stage=1, x=9, y=2)))
        self.assertTrue(predicate(snapshot(decision=5, kind=1, stage=1, x=9, y=2)))
        for other in ({"kind": 3}, {"y": 3}, {"final_destination": True}, {"stage": 5}):
            with self.subTest(other=other), self.assertRaises(SmokeFailure):
                predicate(snapshot(**dict({"decision": 5, "kind": 1, "stage": 1, "x": 9, "y": 2}, **other)))

    def test_running_clock_catches_up_only_once_the_arrival_interrupt_clears(self):
        # A clock started after an arrival: the receipt's revision first, still
        # interrupted, then cleared (one more revision) a frame later.
        clock = {"compression_active": True, "compression_mode": 2, "time_control_revision": 44}
        seen = []

        def status(probe, deadline, guard):
            seen.append(None)
            return dict(clock, time_interrupted=len(seen) < 3, time_control_revision=44 if len(seen) < 3 else 45)

        receipt = {"result_control_revision": 44}
        with patch.object(campaign, "clock_status", status), patch.object(campaign.time, "sleep"):
            self.assertTrue(campaign.clock_caught_up(None, time.monotonic() + 5, None, receipt, campaign.TIME_FIVE_MINUTES))
        self.assertEqual(len(seen), 3)
        # A clock the server stopped again needs no clearing: it is caught up, stopped.
        stopped = dict(clock, compression_active=False, time_interrupted=True)
        with patch.object(campaign, "clock_status", lambda *_: stopped):
            self.assertFalse(campaign.clock_caught_up(None, time.monotonic() + 5, None, receipt, campaign.TIME_FIVE_MINUTES))

    def test_both_clients_must_draw_the_same_notice(self):
        box = dict(drawn("Squad 1 has noticed someone in sector B9: Woods", ["Continue", "Stop"], 2), squad="1")
        self.assertEqual(notice.box_evidence([box, dict(box)])["labels"], ["Continue", "Stop"])
        with self.assertRaises(SmokeFailure):
            notice.box_evidence([box, dict(box, text="Squad 2 has noticed someone in sector B9: Woods")])


if __name__ == "__main__":
    unittest.main()
