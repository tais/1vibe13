"""Attach probe helpers."""
import unittest

import full_engine_coop_installed_attach as attach


class AttachProbeTests(unittest.TestCase):
    def test_seed_line_and_slots(self):
        text = "[co-op entry test] attach seeded: actor=0:1; gun=1; attachment=207; pocket=25; hand=1"
        self.assertEqual(attach.parse_seed(text), {"actor": (0, 1), "gun": 1, "attachment": 207, "pocket": 25})
        inventory = {"slots": [{"slot": 0, "item": 176}, {"slot": 5, "item": 1}, {"slot": 25, "item": 0}]}
        self.assertEqual(attach.slot_item(inventory, attach.HAND), 1)
        self.assertEqual(attach.slot_item(inventory, 25), 0)
        self.assertIsNone(attach.slot_item(inventory, 40))

    def test_the_hand_is_the_native_hand_slot_not_the_helmet(self):
        self.assertEqual(attach.HAND, 5)

    def test_select_merc_tabs_until_the_seeded_merc_is_selected(self):
        ring = [(0, 1), (1, 1), (2, 1)]
        probe = FakeProbe(ring)
        ui = attach.select_merc(probe, None, (2, 1), len(ring), 1.0)
        self.assertEqual(tuple(ui["actor"]), (2, 1))
        self.assertEqual(probe.sent.count("SELECT_NEXT_INPUT"), 2)
        probe = FakeProbe(ring, start=2)
        attach.select_merc(probe, None, (2, 1), len(ring), 1.0)
        self.assertNotIn("SELECT_NEXT_INPUT", probe.sent)

    def test_select_merc_fails_when_tab_does_nothing_or_never_reaches_the_merc(self):
        with self.assertRaises(attach.SmokeFailure):
            attach.select_merc(FakeProbe([(0, 1), (1, 1)], tab_works=False), None, (1, 1), 2, 0.3)
        probe = FakeProbe([(0, 1), (1, 1)])
        with self.assertRaises(attach.SmokeFailure):
            attach.select_merc(probe, None, (9, 1), 2, 1.0)
        self.assertEqual(probe.sent.count("SELECT_NEXT_INPUT"), 3)


class FakeProbe:
    """INVENTORY_UI reports the selected merc; SELECT_NEXT_INPUT is stock's Tab."""
    def __init__(self, ring, start=0, tab_works=True):
        self.ring, self.index, self.tab_works, self.sent = ring, start, tab_works, []

    def send(self, verb, *arguments):
        self.sent.append(verb)
        if verb == "SELECT_NEXT_INPUT" and self.tab_works:
            self.index = (self.index + 1) % len(self.ring)
        return len(self.sent)

    def receive(self, request, kind, deadline, guard):
        if self.sent[request - 1] == "INVENTORY_UI":
            return {"kind": "inventory_ui", "ready": True, "actor": list(self.ring[self.index])}
        return {"kind": "select_next_input", "queued": True}


if __name__ == "__main__":
    unittest.main()
