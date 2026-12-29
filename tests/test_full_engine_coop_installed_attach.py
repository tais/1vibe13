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

    def test_only_places_stock_shows_are_tried(self):
        self.assertEqual(attach.places_to_try({"places": [[300, 500], [-1, -1], [340, 500]]}), [(300, 500), (340, 500)])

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


class HeldCursorTests(unittest.TestCase):
    def test_the_cursor_must_be_the_held_items_own_picture(self):
        class Cursor:
            def __init__(self, replies):
                self.replies, self.sent = list(replies), 0
            def send(self, verb):
                self.sent += 1
                return self.sent
            def receive(self, request, kind, deadline, guard):
                return self.replies.pop(0) if len(self.replies) > 1 else self.replies[0]
        good = {"cursor": 14, "held_item": 207, "held_picture": [12, 3], "extern_picture": [12, 3]}
        self.assertEqual(attach.held_cursor(Cursor([{"cursor": 0}, good]), None, 207, 1.0), good)
        for bad in ({**good, "extern_picture": [12, 4]}, {**good, "held_item": 5}, {**good, "cursor": 0},
                    {**good, "held_picture": [0, 0], "extern_picture": [0, 0]}):
            with self.assertRaises(attach.SmokeFailure):
                attach.held_cursor(Cursor([bad]), None, 207, 0.3)


class FakeProbe:
    """INVENTORY_UI reports the selected merc; SELECT_NEXT_INPUT is stock's Space."""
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
