"""Use-item probe helpers."""
import unittest

import full_engine_coop_installed_use_item as use_item


class UseItemProbeTests(unittest.TestCase):
    def test_seed_is_read_for_the_right_merc(self):
        text = "[co-op entry test] thirsty: actor=1:2; breath=60; canteen=214\n"
        self.assertEqual(use_item.thirsty(text, (1, 2)), {"breath": 60, "canteen": 214})
        self.assertIsNone(use_item.thirsty(text, (0, 1)))

    def test_breath_needs_both_clients_to_agree(self):
        state = lambda breath: {"actors": [{"slot": 1, "inc": 2, "pose": True, "breath": breath}]}
        self.assertEqual(use_item.shared_breath([state(80), state(80)], (1, 2)), 80)
        self.assertIsNone(use_item.shared_breath([state(80), state(60)], (1, 2)))

    def test_message_lines_decode_the_replicated_units(self):
        reply = {"history": [{"seq": 4, "color": 144, "priority": 0, "text": [ord(c) for c in "Vinny drank Canteen"]},
                             {"seq": 5, "color": 160, "priority": 1, "text": [ord(c) for c in "Interrupt!"]}]}
        self.assertEqual(use_item.lines(reply), [(4, "Vinny drank Canteen", 144), (5, "Interrupt!", 160)])
        self.assertEqual(use_item.lines({}), [])

    def test_the_drink_line_is_stock_text(self):
        self.assertTrue(use_item.DRANK.search("Vinny drank Canteen"))
        self.assertTrue(use_item.DRANK.search("Vinny drank some Beer"))
        self.assertFalse(use_item.DRANK.search("Vinny is all bandaged."))

    def test_what_somebody_says_is_told_from_the_other_lines(self):
        line = lambda seq, priority, text: {"seq": seq, "color": 1, "priority": priority, "text": [ord(c) for c in text]}
        reply = {"history": [line(1, 1, 'Bull: "We fried \'em all."'), line(2, 0, 'SOLDIER: "Over here!"'), line(3, 1, "Vinny drank Canteen")]}
        self.assertEqual(use_item.spoken(reply), ['Bull: "We fried \'em all."'])
        self.assertEqual(use_item.spoken({}), [])


if __name__ == "__main__":
    unittest.main()
