import unittest
from unittest.mock import patch

import full_engine_coop_installed_battle_windows as windows


class Client:
    """A client whose window goes through these states, one for each click; the last one is no window."""

    def __init__(self, name, *states):
        self.name, self.states, self.clicks = name, list(states), []

    def send(self, verb, *arguments):
        return verb, arguments

    def receive(self, request, kinds, deadline, guard):
        verb, arguments = request
        if verb == "MAP":
            return {"kind": "map", self.name: self.states[0] if self.states else {"shown": False}}
        self.clicks.append(arguments[0] // 10)
        self.states.pop(0)
        return {"kind": "click", "queued": True}


def buttons(count, enabled=(), down=()):
    return [{"rect": [index * 10, 0, 8, 8], "enabled": index in enabled, "down": index in down} for index in range(count)]


def placement(*enabled):
    return {"shown": True, "picture": True, "buttons": buttons(4, enabled)}


def fight(*enabled, down=()):
    return {"shown": True, "buttons": buttons(10, enabled, down)}


class BattleWindows(unittest.TestCase):
    def setUp(self):
        patcher = patch.object(windows.time, "sleep")
        patcher.start()
        self.addCleanup(patcher.stop)

    def test_every_player_spreads_and_is_done(self):
        clients = [Client("placement", placement(0, 1, 2), placement(0, 1, 2, 3)) for _ in range(2)]
        self.assertTrue(windows.place_squads(clients, None, 5))
        self.assertEqual([client.clicks for client in clients], [[windows.SPREAD, windows.PLACED]] * 2)

    def test_done_waits_until_the_mercs_stand(self):
        self.assertIsNone(windows.next_placement_click(placement(0, 1, 2), windows.SPREAD))
        self.assertIsNone(windows.next_placement_click(placement(0, 1, 2, 3), windows.PLACED))
        self.assertIsNone(windows.next_placement_click(dict(placement(1), picture=False), None))

    def test_no_window_is_no_answer(self):
        with self.assertRaises(windows.SmokeFailure):
            windows.place_squads([Client("placement")], None, 0.01)
        self.assertFalse(windows.finish_autoresolve([Client("autoresolve")], None, 5))

    def test_the_autoresolve_runs_to_its_end(self):
        client = Client("autoresolve", fight(0, 1, 2, 3), fight(4, 5), fight(6, 8))
        self.assertTrue(windows.finish_autoresolve([client], None, 5))
        self.assertEqual(client.clicks, [windows.FINISH, windows.NO, windows.DONE_WIN])

    def test_a_button_that_is_down_is_not_pressed_again(self):
        self.assertIsNone(windows.next_autoresolve_click(fight(0, 1, 2, 3, down=(3,))))


if __name__ == "__main__":
    unittest.main()
