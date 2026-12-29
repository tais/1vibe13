#!/usr/bin/env python3
"""A picture gallery: single player and the co-op client side by side, scene by scene.

Both sides are the real programs on an installed JA2, without a window: the single-player game
(installed_single_player) and the co-op client of a server that only it has joined. The same mercs
(the four starters) stand on the same tiles with the same things, set by the same code in the program
that owns the world (tests/installed_gallery_stage.cpp). From there on a scene is played as a player
plays it: the mouse at stock's own places and stock's keys (tests/installed_gallery_view.cpp).

    full_engine_coop_installed_gallery.py --out DIR                       every scene, both sides
    full_engine_coop_installed_gallery.py --out DIR --scene door,talk --side coop
    full_engine_coop_installed_gallery.py --list

DIR gets <scene>-single.png, <scene>-coop.png and <scene>-both.png. A scene that is not reached is
named, its picture shows how far it came, and the others go on. A side run alone is put beside the
other side's picture of an earlier run in the same DIR. The installation is only read.

What a scene is: a function that brings a side to it, yields for the picture and then closes what it
opened. The sides differ only in the classes Single and Coop. In single player stock itself says whether
the thing is open; the co-op client draws some things from the server's state, so there it counts that
the picture changed.
"""
import argparse
import itertools
import json
from pathlib import Path
import shutil
import signal
import sys
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard, start_plot
from full_engine_coop_installed_map_travel import set_resolution
from full_engine_coop_installed_movement import MovementFailure, _guard, _Probe
from full_engine_coop_installed_peaceful_sector import SECURED_MARKER
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, fingerprint_installed_inputs, free_loopback_port, installed_content_roots, log_text,
    make_private_directory, make_run_root, process_environment, selected_configuration, server_command,
    wait_for_marker, wait_for_markers,
)
from installed_gallery_pictures import complete, read_png, side_by_side, write_png

ROOT = Path(__file__).resolve().parents[1]
RESOLUTIONS = {"1280x720": 4, "1024x768": 5}    # SCREEN_RESOLUTION in Ja2.ini
SIDES = ("single", "coop")
HOME = (9, 1)                                   # A9, where the four land
BATTLE_SECTOR, BATTLE_GARRISON = (10, 1), 5     # A10, for the panel before a battle
TONY, TONYS_SECTOR = 91, (5, 3)                 # San Mona, C5
# Of the 768 parts of the picture: a menu came up, another screen, the merc's panel and the shop over it.
CHANGED, ANOTHER, SHOP = 8, 250, 450
CAR = (-187, 150)       # the burnt car on the screen, seen from the tile where the squad stands
OPEN = ("item_box", "pickup_menu", "door_menu", "move_menu", "talk_panel", "overhead", "plotting", "assign_menu",
        "contract_menu", "sector_items", "map_inventory", "prebattle")      # what G_LOOK tells and Escape closes
SCREEN = {"battle": "tactical", "quiet": "tactical", "shop": "tactical", "map": "map", "prebattle": "map",
          "laptop": "laptop"}                   # where each place's scenes start
OPTIONS = "Ja2_Options.ini"                     # one of Ja2.ini's MERGE_INI_FILES
# What this run adds to the installed options: nobody is away on another job, so both sides hire the same four.
SAME_START = """[Recruitment Settings]
MERCS_CAN_BE_ON_ASSIGNMENT = 2
MERCS_RANDOM_START_SALARY = FALSE
"""
KINDS = ("look", "cells", "spot", "tile", "regions", "done", "people", "stage", "state", "inventory_ui", "center",
         "map_boxes", "conversation", "door_menu", "grid_point", "actor_screen", "cursor", "error")
NOT_YET = ("somebody still acts", "not the players' turn", "not in the sector", "no sector is loaded",
           "no squad on the map")


class SceneFailure(SmokeFailure):
    """This scene was not reached; the others may be."""


class Refused(SceneFailure):
    """The program answered a line with an error."""


FAILURES = (SmokeFailure, MovementFailure, ValueError, OSError, KeyError)


def shows(look, thing):
    """Whether stock says that `thing` is up: a flag of G_LOOK, or name=value."""
    name, _, value = thing.partition("=")
    return look.get(name) == value if value else bool(look.get(name))


def changed_cells(before, now):
    """How many of the parts that stood still before look different now."""
    return sum(1 for index, cell in before.items() if now[index] != cell)


def still_cells(first, second):
    """The parts of the picture that did not move between two looks."""
    return {index: cell for index, (cell, other) in enumerate(zip(first, second)) if cell == other}


def with_options(text):
    """The virtual file system's configuration with one more folder over the game's, whose options count."""
    lines, found = [], False
    for line in text.splitlines():
        name, equals, value = line.partition("=")
        if equals and name.strip() == "PROFILES":
            profiles = [one.strip() for one in value.split(",")]
            line, found = f"PROFILES = {', '.join([*profiles[:-1], 'Gallery', profiles[-1]])}", True
        lines.append(line)
    if not found:
        raise SmokeFailure("the vfs configuration names no PROFILES")
    return "\n".join([*lines, "", "[PROFILE_Gallery]", "NAME = Gallery", "LOCATIONS = gallery_dir", "PROFILE_ROOT = ", "",
                      "[LOC_gallery_dir]", "TYPE = DIRECTORY", "PATH = Gallery", "MOUNT_POINT = ", ""])


def prepare(run, installed, resolution=None):
    """A private folder to run in, with the start that both sides share."""
    ini, configuration, roots = installed
    make_run_root(run, ini, configuration, roots)
    (run / "Gallery").mkdir()
    (run / "Gallery" / OPTIONS).write_text(SAME_START, encoding="utf-8")
    copy = run / configuration.name
    copy.write_text(with_options(copy.read_text(encoding="utf-8", errors="surrogateescape")),
                    encoding="utf-8", errors="surrogateescape")
    if resolution:
        set_resolution(run / ini.name, resolution)


class Side:
    """One program that shows the game (view) and the one that owns its world (truth)."""

    kind = ""

    def __init__(self, args, run, out, supervisor):
        self.args, self.run, self.out, self.supervisor = args, run, out, supervisor
        self.view = self.truth = self.guard = None
        self.at = "landed"                      # the stage last set in the world
        self.squad, self.enemy, self.map_before = {}, {}, {}

    # Asking and waiting.
    def ask(self, probe, verb, *arguments, within=30):
        reply = probe.receive(probe.send(verb, *arguments), KINDS, time.monotonic() + within, self.guard)
        if reply["kind"] == "error":
            raise Refused(f"{verb}: {reply['error']}")
        return reply

    def wait(self, what, test, within=20, every=0.2):
        until = time.monotonic() + within
        while time.monotonic() < until:
            self.guard()
            if found := test():
                return found
            time.sleep(every)
        raise SceneFailure(f"{what} never came")

    def look(self):
        return self.ask(self.view, "G_LOOK")

    def people(self):
        return self.ask(self.truth, "S_PEOPLE")

    def stage(self, verb, *arguments, within=60):
        """Sets the scene in the world, once nobody acts any more."""
        until = time.monotonic() + within
        while True:
            try:
                return self.ask(self.truth, verb, *arguments)
            except Refused as refusal:
                if time.monotonic() > until or not any(reason in str(refusal) for reason in NOT_YET):
                    raise
            time.sleep(0.5)

    def settled(self, within=120, calm=1.0):
        """Nobody acts or talks, and in a turn battle it is the players' turn."""
        since = None
        until = time.monotonic() + within
        while time.monotonic() < until:
            now = self.people()
            if now["pending"] or now["talking"] or (now["turn_based"] and now["team"] != 0):
                since = None
            elif since is None:
                since = time.monotonic()
            elif time.monotonic() - since >= calm:
                return now
            time.sleep(0.2)
        raise SceneFailure("the sector never came to rest")

    # The player's hands.
    def key(self, name, *held):
        self.ask(self.view, "G_KEY", name, *held)

    def mouse(self, point):
        self.ask(self.view, "G_MOUSE", *point)

    def press(self, point, button="LEFT", hold=80, *held):
        self.ask(self.view, "G_PRESS", *point, button, hold, *held)

    def spot(self, name, *numbers):
        found = self.ask(self.view, "G_SPOT", name, *numbers)
        if not found["found"]:
            raise SceneFailure(f"{name} {numbers or ''} is not on the screen: {found['box']}")
        return found["point"]

    def tile(self, grid, up=0):
        found = self.ask(self.view, "G_TILE", grid, up)
        if not found["found"]:
            raise SceneFailure(f"tile {grid} is not on the screen")
        return found["point"]

    # What the picture shows.
    def cells(self):
        digits = self.ask(self.view, "G_CELLS")["cells"]
        return [digits[at:at + 2] for at in range(0, len(digits), 2)]

    def still(self):
        first = self.cells()
        time.sleep(0.4)
        return still_cells(first, self.cells())

    def opens(self, thing, act, within=8, rest=0.6, change=CHANGED, tries=1):
        """Does `act` and waits until `thing` is up. In co-op as much `change` in the picture counts too. A click while
        somebody talks only ends their words, as in stock: then a player does it again."""
        before = self.still() if self.kind == "coop" else {}

        def there():
            if shows(self.look(), thing):
                return True
            if self.kind == "single" or (told := self.told(thing)) is False:
                return False
            return told or changed_cells(before, self.cells()) >= change

        for left in reversed(range(tries)):
            act()
            try:
                self.wait(thing.replace("_", " "), there, within)
                break
            except SceneFailure:
                if not left:
                    raise
        time.sleep(rest)

    def closes(self, thing, act):
        """Does `act` until `thing` is gone; the co-op client's own panels go with the first."""
        for _ in range(3):
            if self.kind == "single" and not shows(self.look(), thing):
                return
            act()
            time.sleep(0.5)
            if self.kind == "coop":
                return

    def picture(self, name):
        """The game's own screenshot, taken now, as <scene>-<side>.png."""
        folder = self.run / "Screenshots"
        before = set(folder.glob("*.png")) if folder.is_dir() else set()
        self.ask(self.view, "G_SHOT")

        def taken():
            fresh = sorted(set(folder.glob("*.png")) - before) if folder.is_dir() else []
            return fresh and complete(fresh[-1].read_bytes()) and fresh[-1]

        shutil.move(self.wait("the screenshot", taken, 10, 0.05), self.out / f"{name}-{self.kind}.png")

    # The stage of a place, set once; the order of the scenes only goes forward.
    def go(self, place):
        if place == self.at:
            return
        if place == "battle":
            self.to_battle()
        else:
            if self.at in ("landed", "battle"):
                self.to_quiet()
            if place == "shop":
                self.to_shop()
        self.at = place

    def to_battle(self):
        self.settled()
        self.squad = self.stage("S_SQUAD")
        self.camera(self.squad["site"])
        self.key("F1")
        self.enemy = self.stage("S_ENEMY")
        self.settled()

    def to_quiet(self):
        self.settled()
        self.stage("S_WIN")
        self.battle_over()
        self.settled()

    def to_shop(self):
        """The squad comes to San Mona, whose dealer is asked for his wares."""
        self.clear()
        self.show("map")
        self.stage("S_VISIT", *TONYS_SECTOR, 0)
        time.sleep(2)
        self.show("tactical")

    # Every scene starts from its place with everything closed, whatever the one before left behind.
    def ready(self, place):
        self.clear()
        self.show(SCREEN[place])
        if place in ("battle", "quiet", "shop"):
            self.settled()
            if place == "quiet":
                self.squad = self.stage("S_SQUAD")
            self.merc_panel(False)
            if place != "shop":
                self.aim(self.squad["site"])
        elif place == "map":
            self.map_as_it_opens()
        elif place == "laptop" and self.look().get("laptop_box", self.kind == "single"):
            self.key("ESC")                     # the notice of new mail, once each time the laptop opens
            time.sleep(1)
            self.show("laptop")

    def clear(self):
        """Closes what stock says is open, one thing after the other. With nothing open Escape would leave the map, so
        it is not pressed then."""
        for _ in range(10):
            look = self.look()
            if look["overhead"]:
                self.key("INSERT")
            elif look["screen"] in ("options", "save", "shop", "box") or any(look[thing] for thing in OPEN):
                self.key("ESC")
            else:
                return
            time.sleep(0.8)
        raise SceneFailure(f"still open: {look['screen']} {[thing for thing in OPEN if look[thing]]}")

    def aim(self, grid):
        """The camera on `grid` and the first merc selected, once nobody's words or a sighting move it any more."""
        self.key("F1")
        for _ in range(8):
            self.camera(grid)
            try:
                first = self.tile(grid)
                time.sleep(0.6)
                if self.tile(grid) == first:
                    return
            except SceneFailure:
                time.sleep(0.6)
        raise SceneFailure(f"the camera does not stay on tile {grid}")

    def map_as_it_opens(self):
        """Towns and teams shown, as the map opens for the first time."""
        for flag, key in (("map_towns", "w"), ("map_teams", "t")):
            if self.kind == "single" and not self.look().get(flag, True):
                self.key(key)
                time.sleep(0.4)

    def show(self, screen):
        """From one screen to the next as a player goes."""
        if screen == "laptop":
            if self.laptop_open():
                return
            self.show("map")
            self.stage("S_SITES")
            self.map_before = self.still()
            self.opens("screen=laptop", lambda: self.press(self.spot("map_laptop")), 15, 1.5, ANOTHER)
            return
        self.leave_laptop()
        now = self.look()["screen"]
        if screen == now:
            return
        if screen == "map":
            for _ in range(4):                  # stock does not hear the key while somebody still acts
                self.settled()
                self.leave_sector()
                try:
                    self.wait("the end of the sector", lambda: self.look()["screen"] != "tactical", 15)
                    break
                except SceneFailure:
                    continue
            self.wait("the strategic map with the team's list", self.map_listed, 90, 0.5)
            time.sleep(1.5)
        else:
            for _ in range(4):                  # a click while somebody talks only ends their words
                # The name selects the merc's sector, the button goes there.
                self.press(self.spot("row_name", 0))
                time.sleep(0.5)
                self.press(self.spot("map_tactical"))
                try:
                    self.wait("the end of the map", lambda: self.look()["screen"] != "map", 15)
                    break
                except SceneFailure:
                    continue
            self.wait("the sector", lambda: self.look()["screen"] == "tactical" and self.people()["loaded"], 90, 0.5)
            self.settled()

    def map_listed(self):
        """The map with the first merc's line on it; the co-op client has to receive the campaign first."""
        return self.look()["screen"] == "map" and self.ask(self.view, "G_SPOT", "row_name", 0)["found"]

    def laptop_open(self):
        """Stock's laptop is a screen; the co-op one may be drawn over the map, which then does not look like itself."""
        look = self.look()
        return look["screen"] == "laptop" or bool(self.kind == "coop" and look["screen"] == "map" and self.map_before and
                                                  changed_cells(self.map_before, self.cells()) >= ANOTHER)

    def leave_laptop(self):
        for act in (lambda: self.press(self.spot("laptop_button", 6)), *[lambda: self.key("ESC")] * 3):
            if not self.laptop_open():
                return
            act()
            time.sleep(1.5)
        if self.laptop_open():
            raise SceneFailure("the laptop does not close")

    def words_over(self):
        """Nobody's words in the picture; who still talks after a while is part of it."""
        until = time.monotonic() + 8
        while time.monotonic() < until and self.look()["talking"]:
            time.sleep(0.2)

    def recover(self):
        """After a scene that failed: a menu that stock does not tell of closes with Escape. On single player's map
        and laptop that would leave them; there clear() closes what is open."""
        if self.kind == "coop" or self.look()["screen"] == "tactical":
            self.key("ESC")
            time.sleep(0.8)

    # What the two sides do differently.
    def told(self, thing):
        """Whether the co-op client itself says that `thing` is up; None when it has no word for it."""

    def camera(self, grid):
        raise NotImplementedError

    def merc_panel_up(self):
        raise NotImplementedError

    def talk_row(self, row):
        """Where a line of the open talk panel stands."""
        raise NotImplementedError

    def person_point(self, stage):
        """Where to click on S_SPEAKER's person: on their body, above the tile they stand on."""
        return self.tile(stage["grid"], 25)

    def merc_panel(self, wanted):
        """Stock's ` changes between the team's panel and the merc's own with the inventory."""
        for _ in range(3):
            if self.merc_panel_up() == wanted:
                return
            self.key("`")
            time.sleep(0.8)
        raise SceneFailure(f"the {'merc' if wanted else 'team'} panel never came")


class Single(Side):
    kind = "single"

    def start(self, installed):
        self.run = self.run / "single"
        prepare(self.run, installed, RESOLUTIONS[self.args.resolution])
        for name in ("Profiles/UserProfile_JA2113", "home"):
            (self.run / name).mkdir(parents=True)
        game = self.supervisor.start("game", [str(self.args.single_executable)], self.run,
                                     {**process_environment(), "HOME": str(self.run / "home"), "JA2_INSTALLED_GALLERY": "1"},
                                     driven=True)
        self.guard = _guard([game])
        self.view = self.truth = _Probe(game)
        self.ask(self.view, "G_QUIET", within=120)
        self.new_game()

    def new_game(self):
        """The main menu, a new game with stock's settings, the four starters, their landing."""
        hired, minute, until = False, None, time.monotonic() + self.args.timeout_seconds
        while time.monotonic() < until:
            look = self.look()
            screen = look["screen"]
            if screen == "menu":
                self.key("n")
            elif screen in ("new_game", "box"):
                self.key("ENTER")
            elif screen == "intro":
                self.key("ESC")
            elif screen == "laptop" and not hired:
                time.sleep(1)
                self.stage("S_STARTERS")
                hired = True
            elif screen == "laptop":
                self.key("ESC")
            elif screen == "map" and hired:
                if look["minute"] == minute:
                    self.key("=", "SHIFT")      # stock's plus: time runs faster
                minute = look["minute"]
            elif screen == "tactical" and sum(1 for one in self.people()["people"] if one["team"] == 0 and one["here"]) >= 4:
                return
            time.sleep(1)
        raise SmokeFailure(f"the four never landed; the game is at {self.look()['screen']}")

    def camera(self, grid):
        self.ask(self.view, "G_CAMERA", grid)

    def merc_panel_up(self):
        return self.look()["panel"] == "merc"

    def talk_row(self, row):
        return self.spot("talk_row", row)

    def battle_over(self):
        self.wait("the end of the battle", lambda: not self.people()["turn_based"], 60)

    def leave_sector(self):
        self.key("m")


class Coop(Side):
    kind = "coop"

    def start(self, installed):
        base = self.run
        prepare(base / "server", installed)
        prepare(base / "client", installed, RESOLUTIONS[self.args.resolution])
        for name in ("server", "client"):
            make_private_directory(base / f"{name}-state")
        self.run = base / "client"
        environment = process_environment()
        environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
        port, timeout = free_loopback_port(), self.args.timeout_seconds
        self.server = self.supervisor.start(
            "server", server_command(self.args.fixture_executable, base / "server-state", port, "new"), base / "server",
            dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory", JA2_INSTALLED_GALLERY="1"), driven=True)
        wait_for_marker(self.server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        client = self.supervisor.start("client", client_command(self.args.client_executable, base / "client-state", port),
                                       self.run, environment, driven=True)
        wait_for_markers([(client, READY_MARKER), (self.server, TACTICAL_SERVER_MARKER),
                          (client, TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        # The server lets the client in anew each time the squad leaves a sector for the map: Omerta, then San Mona.
        self.guard = qualification_guard(self.server, [client], planned_reconnects=2)
        self.view, self.truth = _Probe(client), _Probe(self.server)
        self.ask(self.view, "G_QUIET")
        self.ask(self.view, "MAP_BOXES", "HOLD")
        # The server waits a little for a second player before it shares the mercs out.
        self.wait("all four mercs for the one player", lambda: len(self.ask(self.view, "STATE")["assigned"]) >= 4, 60, 0.5)

    def tile(self, grid, up=0):
        try:
            return super().tile(grid, up)
        except Refused:
            x, y = self.ask(self.view, "GRID_POINT", grid).get("point") or (0, -1)
            if y < up:
                raise SceneFailure(f"tile {grid} is not on the screen")
            return x, y - up

    def camera(self, grid):
        if not self.ask(self.view, "CENTER", grid).get("centred"):
            raise SceneFailure(f"the camera does not go to tile {grid}")
        time.sleep(0.3)

    def told(self, thing):
        try:
            if thing == "door_menu":
                return bool(self.ask(self.view, "DOOR_MENU").get("open"))
            if thing == "talk_panel":
                return bool((self.ask(self.view, "CONVERSATION").get("panel") or {}).get("shown"))
        except Refused:                         # a client without this verb
            pass
        return None

    def merc_panel_up(self):
        return bool(self.ask(self.view, "INVENTORY_UI").get("open"))

    def talk_row(self, row):
        panel = self.ask(self.view, "CONVERSATION").get("panel") or {}
        if not panel.get("shown"):
            raise SceneFailure("the talk panel is gone")
        left, top, right, bottom = panel["rows"][row]["box"]
        return (left + right) // 2, (top + bottom) // 2

    def person_point(self, stage):
        # The merc stands so near that the two bodies overlap; what is free of the merc's is the person's alone.
        seen = []

        def at_rest():                          # the merc's new place reaches the client a moment later
            seen.append([self.ask(self.view, "ACTOR_SCREEN", *stage[who]) for who in ("person", "merc")])
            return (len(seen) > 1 and all(one["found"] for one in seen[-1]) and
                    [one["box"] for one in seen[-1]] == [one["box"] for one in seen[-2]])

        self.wait("the merc beside the person", at_rest, 10, 0.5)
        (left, top, right, bottom), merc = (one["box"] for one in seen[-1])
        if left < merc[0] < right:
            right = merc[0]
        elif left < merc[2] < right:
            left = merc[2]
        return (left + right) // 2, top + (bottom - top) // 3

    def battle_over(self):
        self.wait("the secured sector", lambda: SECURED_MARKER in log_text(self.server), 90)
        time.sleep(1)

    def leave_sector(self):
        # m only shows this player the map. A time key there asks whether everybody leaves the sector, and Enter is
        # stock's YES; the slower key runs no time afterwards.
        for name in ("m", "-", "ENTER"):
            self.key(name)
            time.sleep(1)


# The scenes, in the order they are played.
SCENES = {}


def scene(place, about):
    def register(play):
        SCENES[play.__name__] = (place, about, play)
        return play
    return register


@scene("battle", "a turn battle, the team's panel")
def battle_team(side):
    side.mouse(side.tile(side.squad["site"]))
    time.sleep(1)
    yield


@scene("battle", "a turn battle, the merc's own panel with the inventory open")
def battle_merc(side):
    side.merc_panel(True)
    side.mouse(side.spot("merc_face"))
    time.sleep(1)
    yield


def described(side, slot):
    side.merc_panel(True)
    if slot < 0:
        raise SceneFailure("the merc has no pocket for the thing")
    side.opens("item_box", lambda: side.press(side.spot("slot", slot), "RIGHT"))
    yield
    side.closes("item_box", lambda: side.key("ESC"))


@scene("battle", "the description box of the rifle in the first merc's hand")
def item_weapon(side):
    yield from described(side, side.squad["gun_slot"])


@scene("battle", "the description box of the first merc's medical kit")
def item_kit(side):
    yield from described(side, side.squad["kit_slot"])


@scene("battle", "the way and its action points to a tile three steps off")
def walk(side):
    side.mouse(side.tile(side.squad["walk"]))
    time.sleep(1.5)
    yield


@scene("battle", "the same tile clicked once: stock's second click walks there")
def walk_confirm(side):
    point = side.tile(side.squad["walk"])
    side.mouse(point)
    time.sleep(1)
    side.press(point)
    time.sleep(1.5)
    yield
    side.press(point, "RIGHT")
    time.sleep(0.5)


@scene("battle", "the mouse on the burnt car, where nobody can walk")
def no_way(side):
    x, y = side.tile(side.squad["site"])
    side.mouse((x + CAR[0], y + CAR[1]))
    time.sleep(1.5)
    yield


@scene("battle", "the mouse on the enemy nine tiles off")
def enemy(side):
    side.mouse(side.tile(side.enemy["grid"], 20))
    time.sleep(1.5)
    print(f"[{side.kind}] the shot: {json.dumps(side.stage('S_SHOT'))}", flush=True)
    yield


@scene("battle", "the menu of the held right button: walk, run, crouch, look, hand, talk")
def move_menu(side):
    side.opens("move_menu", lambda: side.press(side.tile(side.squad["walk"]), "RIGHT", 700))
    yield
    side.closes("move_menu", lambda: side.key("ESC"))


@scene("battle", "the skills menu ($)")
def skills_menu(side):
    side.mouse(side.tile(side.squad["walk"]))
    regions = side.look()["regions"]
    before = side.still()
    side.key("$")
    side.wait("the skills menu", lambda: side.look()["regions"] > regions or
              changed_cells(before, side.cells()) >= CHANGED, 8)
    time.sleep(0.6)
    yield
    side.key("ESC")


@scene("battle", "the whole sector (Insert)")
def overhead(side):
    side.opens("overhead", lambda: side.key("INSERT"), rest=1.5)
    yield
    side.closes("overhead", lambda: side.key("INSERT"))


@scene("battle", "the bar on top while the enemy has the turn")
def enemy_turn(side):
    side.key("d")
    side.wait("the enemy's turn", lambda: shows(side.look(), "top_bar") or side.people()["team"] != 0, 15, 0.02)
    yield
    side.settled()


@scene("quiet", "the list over a pile of six things")
def pickup(side):
    pile = side.stage("S_PILE")
    side.camera(pile["grid"])
    point = side.tile(pile["grid"])
    side.mouse(point)
    time.sleep(2)                               # stock's hand comes after a rest on the pile
    side.opens("pickup_menu", lambda: side.press(point), 6, tries=3)
    yield
    side.closes("pickup_menu", lambda: side.key("ESC"))


@scene("quiet", "the menu at a locked door")
def door(side):
    def spot():                                 # the door's picture stands above its tile, beside the merc in front of it
        x, y = side.tile(found["door"], up)
        return x + beside, y

    for beside, up in ((-14, 25), (-14, 12), (14, 25), (0, 12), (0, 40)):
        found = side.stage("S_DOOR")
        side.camera(found["door"])
        try:
            side.mouse(spot())
            time.sleep(1)
            side.opens("door_menu", lambda: side.press(spot()), 6)
            break
        except SceneFailure:
            continue
    else:
        cursor = side.ask(side.view, "CURSOR") if side.kind == "coop" else {}
        raise SceneFailure(f"the door's menu never came (cursor {cursor.get('cursor')} at {cursor.get('mouse')})")
    yield
    side.closes("door_menu", lambda: side.key("ESC"))


def talks(side, *profile):
    """The first merc talks to somebody beside them, with stock's talk cursor."""
    person = side.stage("S_SPEAKER", *profile)
    side.camera(person["grid"])
    point = side.person_point(person)
    side.mouse(point)
    time.sleep(1.5)
    side.opens("talk_panel", lambda: side.press(point), 6, 3, tries=3)


@scene("quiet", "the panel of a talk with somebody in Omerta")
def talk(side):
    talks(side)
    yield
    side.closes("talk_panel", lambda: side.key("ESC"))


@scene("map", "the strategic map with the first merc selected")
def map_merc(side):
    side.press(side.spot("row_name", 0))
    time.sleep(1.2)
    yield


@scene("map", "the assignment menu of the first merc")
def assign_menu(side):
    side.opens("assign_menu", lambda: side.press(side.spot("row_assignment", 0)))
    yield
    side.closes("assign_menu", lambda: side.key("ESC"))


@scene("map", "the contract menu of the first merc")
def contract_menu(side):
    side.opens("contract_menu", lambda: side.press(side.spot("row_contract", 0)))
    yield
    side.closes("contract_menu", lambda: side.key("ESC"))


@scene("map", "a way plotted two sectors on, with the time it takes")
def travel(side):
    if side.kind == "single":
        side.opens("plotting", lambda: side.press(side.spot("row_destination", 0)))
    else:
        start_plot(side.view, HOME, None, time.monotonic() + 30, side.guard)
    side.mouse(side.spot("sector", HOME[0] + 2, HOME[1] + 2))
    time.sleep(2.5)
    yield
    side.closes("plotting", lambda: side.key("ESC"))


@scene("map", "the options screen")
def options(side):
    side.opens("screen=options", lambda: side.press(side.spot("map_options")), 15, 1.5, ANOTHER)
    yield


@scene("map", "the save screen (Ctrl+S on the map)")
def save(side):
    side.opens("screen=save", lambda: side.key("s", "CTRL"), 15, 1.5, ANOTHER)
    yield


@scene("map", "the map with the merc's inventory and what lies in the sector")
def map_inventory(side):
    side.press(side.spot("row_name", 0))
    side.opens("map_inventory", lambda: side.press(side.spot("map_hand")))
    side.press(side.spot("map_items"))
    time.sleep(0.6)
    side.opens("sector_items", lambda: side.press(side.spot("sector", *HOME)), change=ANOTHER)
    yield


@scene("laptop", "the laptop as it opens")
def laptop(side):
    time.sleep(1)
    yield


def laptop_page(side, button, page):
    side.opens(f"laptop={page}", lambda: side.press(side.spot("laptop_button", button)), 10, 1.5)


@scene("laptop", "the mails")
def mail(side):
    laptop_page(side, 0, "mail")
    yield


@scene("laptop", "the finances")
def finances(side):
    laptop_page(side, 5, "finances")
    yield


@scene("laptop", "the personnel page")
def personnel(side):
    laptop_page(side, 3, "personnel")
    yield


AIM, BOBBY_RAY, MERC = 0, 1, 3                  # laptop.h's bookmarks


def web_page(side, bookmark, page):
    """The web button, the bookmark, and stock's wait for the page. The first press may only bring the last page."""
    for _ in range(3):
        try:
            side.opens("bookmarks", lambda: side.press(side.spot("laptop_button", 1)), 4)
            break
        except SceneFailure:
            continue
    else:
        raise SceneFailure("the bookmarks never came")
    side.opens(f"laptop={page}", lambda: side.press(side.spot("bookmark", bookmark)), 30, 5)


@scene("laptop", "a member's page at A.I.M.")
def aim_member(side):
    web_page(side, AIM, "aim")
    side.press(side.spot("aim_members"))
    time.sleep(3)
    side.opens("laptop=aim_member", lambda: side.key("f"), 10, 3)
    yield


@scene("laptop", "the M.E.R.C. page")
def merc_page(side):
    web_page(side, MERC, "merc")
    yield


@scene("laptop", "Bobby Ray's guns")
def bobby_guns(side):
    web_page(side, BOBBY_RAY, "bobby")
    side.opens("laptop=bobby_guns", lambda: side.press(side.spot("bobby_guns")), 15, 3)
    yield


@scene("shop", "Tony's shop in San Mona")
def shop(side):
    talks(side, TONY)
    row = side.talk_row(4)                      # Buy/Sell stands in the place of Give at a dealer

    def buy():                                  # once the panel is gone the same click would be a walk
        if side.told("talk_panel") or shows(side.look(), "talk_panel"):
            side.press(row)

    # The merc's panel alone is no shop: more has to change than that.
    side.opens("screen=shop", buy, 15, 2, SHOP, tries=3)
    yield


@scene("prebattle", "the panel before the battle for A10")
def prebattle(side):
    side.opens("prebattle", lambda: side.stage("S_VISIT", *BATTLE_SECTOR, BATTLE_GARRISON), 30, 2)
    yield


def chosen_scenes(text):
    """The names of --scene in the order they are played."""
    names = [name for name in text.replace(" ", "").split(",") if name] if text else list(SCENES)
    unknown = [name for name in names if name not in SCENES]
    if unknown or not names:
        raise ValueError(f"no such scene: {', '.join(unknown) or text}; there are {', '.join(SCENES)}")
    return [name for name in SCENES if name in names]


def play(side, names):
    """Every scene of one side: name to an empty text, or to why it was not reached."""
    results = {}
    for place, group in itertools.groupby(names, lambda name: SCENES[name][0]):
        group = list(group)
        reached = ""
        try:
            side.go(place)
        except FAILURES as error:
            reached = f"{place}: {error}"
        for name in group:
            began = time.monotonic()
            results[name] = reached or play_one(side, name, place)
            if reached:
                keep_failure(side, name)
            print(f"[{side.kind}] {name}: {results[name] or 'ok'} ({time.monotonic() - began:.0f} s)", flush=True)
    return results


def play_one(side, name, place):
    steps = SCENES[name][2](side)
    try:
        side.ready(place)
        next(steps, None)
        if name != "enemy_turn":                # which would be over
            side.words_over()
        side.picture(name)
    except FAILURES as error:
        keep_failure(side, name)
        steps.close()
        return str(error) or type(error).__name__
    try:
        for _ in steps:
            pass
    except FAILURES as error:
        # The picture is good; what follows may stand on something still open.
        print(f"[{side.kind}] {name}: did not close: {error}", flush=True)
        recover(side)
    return ""


def keep_failure(side, name):
    """How far it came, as a picture, and a clean table for the next scene."""
    try:
        side.picture(name)
    except FAILURES:
        pass
    recover(side)


def recover(side):
    try:
        side.recover()
    except FAILURES:
        pass


def join_pictures(out, name, failed):
    """<scene>-both.png from what there is; `failed` names the sides that did not reach it."""
    halves = []
    for kind in SIDES:
        path = out / f"{name}-{kind}.png"
        try:
            halves.append(read_png(path.read_bytes()))
        except (OSError, ValueError):
            halves.append(None)
    if halves == [None, None]:
        return False
    words = {"single": "single player", "coop": "co-op"}
    labels = [f"{words[kind]} - {name}" + (" - not reached" if kind in failed or half is None else "")
              for kind, half in zip(SIDES, halves)]
    (out / f"{name}-both.png").write_bytes(write_png(*side_by_side(*halves, *labels)))
    return True


def summary(names, results):
    """One line a scene."""
    lines = []
    for name in names:
        words = [f"{kind} {'ok' if not told[name] else 'FAILED: ' + told[name]}" for kind, told in results.items()]
        lines.append(f"{name}: {'; '.join(words)}")
    return lines


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--single-executable", type=Path, default=ROOT / "build/installed_single_player")
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--scene", default="", help="names with commas between them; all without it")
    parser.add_argument("--side", choices=(*SIDES, "both"), default="both")
    parser.add_argument("--resolution", choices=RESOLUTIONS, default="1024x768")
    parser.add_argument("--out", type=Path, help="the folder for the pictures")
    parser.add_argument("--list", action="store_true", help="name the scenes and stop")
    parser.add_argument("--timeout-seconds", type=float, default=300, help="for the start of a side")
    args = parser.parse_args(argv)
    if not 30 <= args.timeout_seconds <= 900:
        parser.error("the start may take 30..900 seconds")
    if not args.list and args.out is None:
        parser.error("--out is missing")
    try:
        args.scenes = chosen_scenes(args.scene)
    except ValueError as error:
        parser.error(str(error))
    args.sides = SIDES if args.side == "both" else (args.side,)
    return args


def run_side(kind, args, installed):
    """One side from its start to its last scene; the other side's run does not depend on it."""
    supervisor = ProcessSupervisor()
    run = Path(tempfile.mkdtemp(prefix=f"ja2-gallery-{kind}-"))
    print(f"[{kind}] logs: {run}", flush=True)
    side = {"single": Single, "coop": Coop}[kind](args, run, args.out, supervisor)
    try:
        side.start(installed)
        return play(side, args.scenes)
    except FAILURES as error:
        print(f"[{kind}] did not start: {error}", flush=True)
        return {name: f"did not start: {error}" for name in args.scenes}
    finally:
        supervisor.cleanup()


def main(argv=None):
    args = parse_arguments(argv)
    if args.list:
        for name, (place, about, _) in SCENES.items():
            print(f"{name:14} {place:10} {about}")
        return 0
    # A time limit's SIGTERM ends the games as well.
    signal.signal(signal.SIGTERM, lambda *_: sys.exit("stopped"))
    args.out = args.out.resolve()
    args.out.mkdir(parents=True, exist_ok=True)
    for name in ("single_executable", "fixture_executable", "client_executable"):
        setattr(args, name, getattr(args, name).resolve())
    data = args.installed_data_root.resolve(strict=True)
    ini, configuration = selected_configuration(data)
    roots = installed_content_roots(data)
    before = fingerprint_installed_inputs([ini, configuration], roots)
    results = {kind: run_side(kind, args, (ini, configuration, roots)) for kind in args.sides}
    for name in args.scenes:
        join_pictures(args.out, name, {kind for kind, told in results.items() if told[name]})
    print("\n".join(summary(args.scenes, results)), flush=True)
    if fingerprint_installed_inputs([ini, configuration], roots) != before:
        print("THE INSTALLATION WAS CHANGED")
        return 1
    return 1 if any(any(told.values()) for told in results.values()) else 0


if __name__ == "__main__":
    raise SystemExit(main())
