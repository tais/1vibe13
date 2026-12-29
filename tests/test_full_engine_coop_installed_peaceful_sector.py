"""A secured sector must stay loaded until an explicit, confirmed shared return."""
import unittest
from unittest import mock

import full_engine_coop_installed_peaceful_sector as peaceful


class FakeServer:
    def __init__(self):
        self.lines = ["[dedicated] co-op sector secured; peaceful tactical play (3)"]


def box(text=None):
    """Stock's message box as the test client reports it (11.24); none without text."""
    return {"shown": text is not None, "rect": [0, 0, 0, 0], "button_count": 2 if text else 0,
            "button": [0, 0, 0, 0], "button_no": [0, 0, 0, 0], "pressed": -1, "text": text or "",
            "label": "Yes" if text else "", "label_no": "No" if text else ""}


def menu():
    """Stock's exit menu as the test client reports it when none stands (11.26)."""
    return {"shown": False, "rect": [0, 0, 0, 0], "ok": [0, 0, 0, 0], "cancel": [0, 0, 0, 0], "labels": ["", ""],
            "options": [["", False, False], ["", False, False], ["", False, False]]}


def ui(sector=3, armed=False, enabled=True, pending=False, ready=True, text=None, map_view=False):
    if not ready:
        return {"kind": "return_map_ui", "ready": False}
    return {"kind": "return_map_ui", "ready": True, "session": 7, "control_revision": 9,
            "groups_revision": 4, "sector": sector, "armed": armed, "exit_armed": False, "exit_group": [0, 0],
            "edge_armed": False, "edge": [0, 0], "bandage_armed": False, "enabled": enabled, "pending": pending,
            "ui_message": {"shown": False, "box": [0, 0, 0, 0], "text": ""}, "box": box(text), "item_box": {"kind": "none"}, "money_box": {"shown": False}, "item_lists": {"pile": 0, "lines": [], "buttons": [], "popup": -1, "cells": []}, "menu": menu(), "exit_tile": -1, "exit_walking": False,
             "map_view": map_view, "map_panel": False}


class ExitMenuTests(unittest.TestCase):
    """Stock's "Exiting Sector" menu (11.26) as the probes read it."""

    def shown(self, load_word="Go to Sector", **changes):
        view = ui()
        view.update(exit_armed=True)
        view["exit_tile"] = 1234
        view["menu"] = {"shown": True, "rect": [270, 120, 260, 110], "ok": [335, 198, 61, 20],
                        "cancel": [405, 198, 61, 20], "labels": ["OK", "Cancel"],
                        "options": peaceful.exit_menu_options(load_word)}
        view["menu"].update(changes)
        return view

    def wait(self, view, load_word="Go to Sector", taken=lambda: False):
        with mock.patch.object(peaceful, "_ui", return_value=view):
            return peaceful.wait_exit_menu(None, lambda: None, float("inf"),
                                           lambda seen: seen["exit_armed"] and seen["exit_tile"] == 1234,
                                           load_word, taken)

    def test_the_menu_with_stocks_words_is_read(self):
        self.assertEqual(self.wait(self.shown())["menu"]["labels"], ["OK", "Cancel"])

    def test_the_load_word_follows_the_crossing(self):
        with self.assertRaises(peaceful.SmokeFailure):
            self.wait(self.shown("Go to Map"))
        self.assertTrue(self.wait(self.shown("Go to Map"), "Go to Map")["menu"]["shown"])

    def test_the_single_merc_can_be_chosen_or_is_the_squad(self):
        for single in (True, False):
            options = peaceful.exit_menu_options("Go to Sector", single=single)
            self.assertEqual(self.wait(self.shown(options=options))["menu"]["options"], options)

    def test_the_squad_goes_whole_unless_somebody_chooses(self):
        options = peaceful.exit_menu_options("Go to Sector")
        options[0], options[1] = ["Selected Merc", True, True], ["All Mercs in Squad", False, True]
        with self.assertRaises(peaceful.SmokeFailure):
            self.wait(self.shown(options=options))

    def test_a_taken_exit_before_the_ok_fails(self):
        with self.assertRaises(peaceful.SmokeFailure):
            self.wait(self.shown(), taken=lambda: True)

    def test_the_ok_click_lands_in_the_ok_button(self):
        clicks = []
        import full_engine_coop_installed_cursor as cursor
        with mock.patch.object(cursor, "click", lambda *args: clicks.append(args[3:])):
            peaceful.press_exit_ok(None, None, None, self.shown())
        self.assertEqual(clicks, [(365, 208, "LEFT")])


class FakeProbe:
    """Answers RETURN_MAP_UI from a mutable view and records queued keys."""
    def __init__(self, server, on_confirm=True, question=peaceful.RETURN_TEXT):
        self.server, self.on_confirm, self.question = server, on_confirm, question
        self.view = ui()
        self.shows_map = True
        self.keys = []
        self.request = 0

    def send(self, verb, *args):
        self.request += 1
        self.last = (verb, args)
        if verb == "RETURN_MAP_INPUT":
            key = args[-1]
            self.keys.append(key)
            if key == peaceful.MAP_KEY:
                self.view = ui(sector=self.view["sector"], map_view=self.shows_map)
            if key == peaceful.TIME_KEY:
                self.view = ui(sector=self.view["sector"], map_view=True, armed=True, text=self.question)
            if key == peaceful.YES_KEY and self.on_confirm:
                self.server.lines.append(peaceful.RETURNING_MARKER)
        return self.request

    def receive(self, request, kind, deadline, guard):
        verb, args = self.last
        if verb == "RETURN_MAP_UI":
            return dict(self.view, request=request)
        return {"request": request, "kind": "return_map_input", "queued": True, "key": args[-1],
                "queued_events": 2, "input_count": len(self.keys)}


class PeacefulSectorTests(unittest.TestCase):
    def run_return(self, probes, server, **kwargs):
        with mock.patch.object(peaceful, "log_text", lambda managed: "\n".join(managed.lines)):
            return peaceful.return_from_secured_sector(probes, lambda: None, server, 5, hold_seconds=0.3, **kwargs)

    def test_confirmed_return_after_hold(self):
        server = FakeServer()
        probes = [FakeProbe(server), FakeProbe(server)]
        evidence = self.run_return(probes, server)
        self.assertEqual(evidence["secured_sector"], 3)
        self.assertEqual(probes[1].keys, [1, 4, 2])
        self.assertEqual(probes[0].keys, [])
        self.assertGreater(evidence["hold_samples"], 0)
        self.assertIs(evidence["physical_input_verified"], False)
        self.assertIs(evidence["paint_verified"], False)

    def test_the_return_needs_stocks_yes_no_box(self):
        # The return was armed but asked in another box (or none): no Enter is sent.
        server = FakeServer()
        probes = [FakeProbe(server), FakeProbe(server, question="Return to map? Enter: confirm")]
        with self.assertRaises(peaceful.SmokeFailure):
            self.run_return(probes, server)
        self.assertEqual(probes[1].keys, [1, 4])

    def test_the_map_is_one_players_look(self):
        server = FakeServer()
        probes = [FakeProbe(server), FakeProbe(server)]
        original = probes[1].send

        def send(verb, *args):
            request = original(verb, *args)
            if verb == "RETURN_MAP_INPUT":
                probes[0].view = ui(map_view=True)
            return request
        probes[1].send = send
        with self.assertRaises(peaceful.SmokeFailure):
            self.run_return(probes, server)
        self.assertEqual(probes[1].keys, [1])
        self.assertNotIn(peaceful.RETURNING_MARKER, server.lines)

    def test_unprompted_return_fails_the_hold(self):
        server = FakeServer()
        probes = [FakeProbe(server), FakeProbe(server)]
        original = probes[0].receive

        def unprompted(request, kind, deadline, guard):
            # The server leaves the sector while the clients are only observing.
            if peaceful.RETURNING_MARKER not in server.lines:
                server.lines.append(peaceful.RETURNING_MARKER)
            return original(request, kind, deadline, guard)
        probes[0].receive = unprompted
        with self.assertRaises(peaceful.SmokeFailure):
            self.run_return(probes, server)

    def test_earlier_returns_and_sectors_are_a_baseline(self):
        server = FakeServer()
        server.lines.append(peaceful.RETURNING_MARKER)
        server.lines.append("[dedicated] co-op sector secured; peaceful tactical play (4)")
        probes = [FakeProbe(server), FakeProbe(server)]
        for probe in probes:
            probe.view = ui(sector=4)
        evidence = self.run_return(probes, server, previous=3)
        self.assertEqual(evidence["secured_sector"], 4)
        self.assertEqual(server.lines.count(peaceful.RETURNING_MARKER), 2)

    def test_missing_secured_marker_fails(self):
        server = FakeServer()
        server.lines = []
        with mock.patch.object(peaceful.time, "monotonic", side_effect=[0.0, 0.0, 10.0, 10.0]):
            with self.assertRaises(peaceful.SmokeFailure):
                self.run_return([FakeProbe(server), FakeProbe(server)], server)

    def test_unloaded_sector_during_hold_fails(self):
        server = FakeServer()
        probes = [FakeProbe(server), FakeProbe(server)]
        original = probes[0].receive
        calls = {"count": 0}

        def flaky(request, kind, deadline, guard):
            calls["count"] += 1
            answer = original(request, kind, deadline, guard)
            return answer if calls["count"] < 2 else dict(ui(ready=False), request=request)
        probes[0].receive = flaky
        with self.assertRaises(peaceful.SmokeFailure):
            self.run_return(probes, server)

    def test_confirmation_must_reach_the_server(self):
        server = FakeServer()
        probes = [FakeProbe(server), FakeProbe(server, on_confirm=False)]
        with mock.patch.object(peaceful, "log_text", lambda managed: "\n".join(managed.lines)):
            with self.assertRaises(peaceful.SmokeFailure):
                peaceful.return_from_secured_sector(probes, lambda: None, server, 1.0, hold_seconds=0.1)


if __name__ == "__main__":
    unittest.main()
