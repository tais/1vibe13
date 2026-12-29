#!/usr/bin/env python3
"""Installed fought battle: two players win the starter battle by fighting it.

Every other battle probe ends its fight with a seeded victory. This one runs the
shipping server program, which has no test hooks, and changes nothing in it: the
mercs walk, look, shoot, reload and end their turns until stock reports the
sector won. Each client acts only for its own mercs and only on what it is shown,
the enemies it can see and the answers to its own orders. A lost battle is
reported as lost, not as a pass.

Then the server is stopped in the won sector: it returns to the map and saves.
With --stop-at-turn, --stop-after-a-death or --stop-in-real-time it is also
stopped once during the fight, which it saves; a new server resumes that battle, both clients come back,
and the players fight on from there.
With --items-on-the-way it ends early instead: a merc sent farther than their
points reach changes what they hold on the next turn, still on the way. With
--idle-player it ends at the first interrupt that is one player's alone: that
player does nothing, and after a minute the other one's D lets it pass. With
--player-gone that player quits, and the server lets it pass by itself.
Orders go through the client's normal controller; this is not physical OS input
or pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_battle_resume import (
    RUN_ROOT_SOURCES, battle_view, resume_battle, stop_and_save_battle,
)
from full_engine_coop_installed_campaign import checkpoint_record, qualification_guard, query
from full_engine_coop_installed_inventory import HAND, _candidate, _inventories
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_npc_dialogue import answer as answer_talk, conversations
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_secured_stop import halt, start_clients, stop_sequence_ok
from full_engine_coop_installed_surrender import answer_if_offered

ROOT = Path(__file__).resolve().parents[1]
PLAYER_TEAM = 0
CONSCIOUS = 15          # stock's OKLIFE
STANDING = 1            # a merc's stance as the client shows it
MOST_AIM = 8            # stock's highest aim level; the gun's own maximum is usually lower
WORTH_IT = 25           # percent; below this a merc saves the ammunition and walks closer
POINT_BLANK = 3         # tiles; this close a merc shoots anyway. Farther away a shown "0" is not worth the
                        # ammunition: 1 hit in 151 shots over the first eleven fights
READY = 1               # the server's answer: this shot can be fired now
APPLIED, REFUSED, DISCARDED, CANCELLED = 3, 2, 4, 5
DROPPED = -1            # a fresh picture came before the server took the order, which it then never ran
STALE = (5, 9, DROPPED)  # the view was behind the server: order again from a fresh one
CELL = 12               # tiles; the search looks at the sector in squares of this size
SEEN_WITHIN = 12        # tiles; a square this close to a merc counts as looked at
CLOSE = 2               # tiles; nearer than this, a merc without a shot stays put
STANDOFF = 60           # player turns without a shot or a walk by anyone: the battle hangs
LOOK_AROUND = 10        # such turns before a merc looks at the last place an enemy was from another side
AROUND = 8              # tiles; how far from it (close to a house nobody sees who lies on its roof)
STRIDE = 5              # tiles walked towards an enemy before looking again
STEP = 8                # points: what a step costs at most on open ground, standing
RESERVE = 40            # points kept when walking, so the merc can still react in the enemy's turn
DOOR_LOCKED = 22        # the answer to a click on a locked door
FORCE, FORCE_TRIES = 4, 12  # the door menu's boot
LOCKPICK, PICK_TRIES, KICKS_FIRST = 3, 4, 4     # its lock pick, tried after so many kicks; a merc needs a kit
UNTRAP = 8              # and its hand that disarms a trap
HURT = 45               # below this a merc leaves a trapped door alone
DOOR_AGAIN = 8          # parts of the sector searched before a door that stayed shut is tried again
IDLE_SECONDS = 60       # CoopIdlePlayerGrace: how long an interrupt waits for a player who does nothing
GONE_SECONDS = 30       # OfflineInterruptGrace: how long it waits for one who is disconnected
LENT_SECONDS = 45       # OfflineLendGrace: after this the other player gets that player's mercs, and could pass
IDLE_LINE = "Press D to let it pass."
INTERRUPT_SECONDS = 180 # one interrupt open for this long: nobody can end it
PATIENCE = 2            # turns without a shot before anyone walks closer: the enemy usually comes
FAR_WALK = 25           # tiles; more than a turn's points
PROBE_REQUESTS = 9000   # a client's question numbers start again before they run out (10000)


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--server-executable", type=Path,
                        default=ROOT / "build/JA2_ENGLISH.app/Contents/MacOS/JA2_ENGLISH",
                        help="the shipping server program, not the test host")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--battle-seconds", type=float, default=1800)
    pause = parser.add_mutually_exclusive_group()
    pause.add_argument("--stop-at-turn", type=int, default=0,
                       help="stop the server in the players' turn with this number, resume, and fight on")
    pause.add_argument("--stop-after-a-death", action="store_true",
                       help="the same in the players' first turn with a body on the ground")
    pause.add_argument("--stop-in-real-time", action="store_true",
                       help="the same the first time the battle drops back to real time")
    pause.add_argument("--items-on-the-way", action="store_true",
                       help="only check that a merc halted on the way may change what they hold")
    pause.add_argument("--idle-player", action="store_true",
                       help="only check that a player who does nothing in an interrupt holds the other for a minute at most")
    pause.add_argument("--player-gone", action="store_true",
                       help="only check that the server lets the interrupt of a player who quits pass by itself")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if not 60 <= args.battle_seconds <= 7200:
        parser.error("the battle's budget must be 60..7200 seconds")
    if not 0 <= args.stop_at_turn <= 200:
        parser.error("the turn to stop in must be 1..200")
    return args


def key(actor):
    return actor["slot"], actor["inc"]


def distance(columns, first, second):
    """Tiles between two grids, diagonal steps counting as one."""
    (row, column), (other_row, other_column) = divmod(first, columns), divmod(second, columns)
    return max(abs(row - other_row), abs(column - other_column))


def own_mercs(state):
    """This client's mercs who can act: alive, conscious and in the sector."""
    assigned = {tuple(identity) for identity in state["assigned"]}
    return [actor for actor in state["actors"] if key(actor) in assigned and actor["active"] and actor["in_sector"] and
            actor["life"] >= CONSCIOUS]


def visible_enemies(state):
    return [actor for actor in state["actors"] if actor["hostile"] and actor["active"] and actor["in_sector"] and
            actor["life"] > 0 and actor["pose"]]


def targets_for(state, merc):
    """The enemies this client sees, the nearest first; those already down last."""
    return sorted(visible_enemies(state), key=lambda enemy: (enemy["life"] < CONSCIOUS,
                                                             distance(state["columns"], merc["grid"], enemy["grid"]),
                                                             key(enemy)))


def towards(columns, start, goal, stride):
    """The tile `stride` steps from start on the straight line to goal (goal itself when nearer)."""
    steps = distance(columns, start, goal)
    if steps <= stride:
        return goal
    (row, column), (goal_row, goal_column) = divmod(start, columns), divmod(goal, columns)
    return (row + round((goal_row - row) * stride / steps)) * columns + column + round((goal_column - column) * stride / steps)


def around(columns, rows, middle, turn, far=AROUND):
    """A tile `far` steps from `middle` in one of the eight directions, the next one each turn; None off the map."""
    down, right = ((-1, 0), (0, 1), (1, 0), (0, -1), (-1, 1), (1, 1), (1, -1), (-1, -1))[turn % 8]
    row, column = middle // columns + down * far, middle % columns + right * far
    return row * columns + column if 0 <= row < rows and 0 <= column < columns else None


def friend_in_the_way(columns, start, goal, friends):
    """Whether one of these tiles (teammates) lies on the straight line from start to goal, between them: stock's
    bullet may hit whoever stands there, so a player does not fire past a teammate."""
    return any(towards(columns, start, goal, step) in friends for step in range(1, distance(columns, start, goal)))


def stride_for(points):
    """How far a merc walks with these points and still keeps the reserve."""
    return max(0, min(STRIDE, (points - RESERVE) // STEP))


def best_shot(answers, point_blank=()):
    """From [(enemy, aim, answer)]: the shot with the most expected hits for the points left, or None.
    A shot under WORTH_IT percent counts only at the enemies in `point_blank`, aimed as well as the points allow."""
    ready = [(enemy, aim, value) for enemy, aim, value in answers if value["outcome"] == READY and value["computed"] and
             0 < value["ap"] <= value["available"]]
    usable = [shot for shot in ready if shot[2]["chance"] >= WORTH_IT]
    if usable:
        return max(usable, key=lambda shot: (shot[2]["chance"] * (shot[2]["available"] // shot[2]["ap"]), shot[2]["chance"]))
    return max((shot for shot in ready if key(shot[0]) in point_blank), key=lambda shot: (shot[2]["chance"], shot[1]),
               default=None)


def cells(columns, rows):
    """The search squares: {square: its middle grid}."""
    return {(row, column): min(row * CELL + CELL // 2, rows - 1) * columns + min(column * CELL + CELL // 2, columns - 1)
            for row in range(-(-rows // CELL)) for column in range(-(-columns // CELL))}


def next_cell(columns, middles, done, grid):
    """The nearest square nobody has looked at yet, or None."""
    left = [cell for cell in middles if cell not in done]
    return min(left, key=lambda cell: (distance(columns, grid, middles[cell]), cell)) if left else None


def next_door(columns, doors, tried, grids):
    """(distance, merc's index, tile) of the closed door nearest to any of these mercs, or None."""
    return min(((distance(columns, grid, door), index, door) for door, is_open in doors.items()
                if not is_open and door not in tried for index, grid in enumerate(grids)), default=None)


def answer(state, command):
    """The server's final answer to this client's order, as (status, reason), or None while it is still out.
    The client sends an order again under a new number when its view was a moment old, so a later number is
    this order's answer too: a client never has two orders out.
    When a merc goes down (or the owners change) the server sends the player a fresh picture and ignores what
    was in flight until it is taken; the client then lets the order go without an answer. That is DROPPED."""
    receipt = state["receipt"]
    if not state["outstanding"] and (not receipt or receipt["command"] < command):
        return None, DROPPED
    if not receipt or receipt["command"] < command or receipt["status"] not in (APPLIED, REFUSED, DISCARDED, CANCELLED) or state["outstanding"]:
        return None
    return receipt["status"], receipt["reason"]


class Fight:
    """Two clients play one battle to its end. `record` collects what happened."""

    def __init__(self, probes, guard, server, seconds, record):
        self.probes, self.guard, self.server = probes, guard, server
        self.deadline = time.monotonic() + seconds
        self.answer_by = self.deadline + 60     # for a client's own answer, so that the end of the time is no hang
        self.record = record
        record.update(shots=[0, 0], hits=[0, 0], reloads=[0, 0], walks=[0, 0], chances=[], refusals={}, turns=0, passes=0, doors=0,
                      enemies_seen=0, enemies_down=0, dead=0, mercs_down=[], talks=[], outcome=None)
        self.secured_before = len(_secured_marker_sectors(server))
        self.enemies, self.down, self.lost, self.dead = {}, set(), set(), set()
        self.owned = set()          # every merc the two players had
        self.busy_turn = 0          # the last player turn somebody shot or walked in
        self.shot_turn = 0          # the last one somebody shot in, or the one the fight began in
        self.in_combat = False
        self.out = set()            # mercs with an empty gun and no ammunition for it
        self.spent = set()          # (turn, merc): nothing useful left to do this turn
        self.passed = set()         # (interrupt, merc)
        self.open_interrupt = (None, 0.0)   # its number, and when it was first seen
        self.looked = set()         # search squares somebody has seen
        self.closed_off = set()     # search squares nobody could walk to
        self.lead = 0               # whose turn it is to go first in a search
        self.doors = {}             # every door seen: its tile and whether it stood open then
        self.tried = {}             # doors somebody went to open, and after how many searches
        self.searched = 0
        self.trapped = set()        # locked doors that gave somebody a shock
        self.no_kit = set()         # mercs the lock pick was refused to: they carry no locksmith's kit
        self.last_seen = None       # (grid, turn) of the last enemy anyone saw
        self.turn = None
        self.columns = 1
        self.stop_when = None       # a check on the state: run() returns there once, with no outcome yet
        self.talk_checked = 0.0     # when the talk panel was last looked at
        self.idle_player = False    # the next interrupt of one player alone is left to wait
        self.leave = None           # or that player quits: ends their client and gives the guard for the rest

    def resume(self, probes, guard, server):
        """Fight on against a server that resumed this battle."""
        self.probes, self.guard, self.server = probes, guard, server
        self.secured_before = len(_secured_marker_sectors(server))
        self.spent.clear()
        self.passed.clear()
        self.open_interrupt = (None, 0.0)
        self.turn = None

    def won(self):
        return len(_secured_marker_sectors(self.server)) > self.secured_before

    def read(self):
        self.probes[:] = [_Probe(probe.managed) if probe.request > PROBE_REQUESTS else probe for probe in self.probes]
        states = _states(self.probes, self.answer_by, self.guard)
        if not all(state.get("ready") and not state["resynchronizing"] for state in states):
            return None
        if states[0]["world"] != states[1]["world"]:
            return None
        self.observe(states)
        return states

    def observe(self, states):
        self.columns = states[0]["columns"]
        for state in states:
            # The dead are no longer marked hostile: whoever was an enemy once stays one here.
            for enemy in (actor for actor in state["actors"] if actor["hostile"] or key(actor) in self.enemies):
                self.enemies[key(enemy)] = enemy["life"]
                if enemy["life"] <= 0:
                    self.down.add(key(enemy))
            for enemy in visible_enemies(state):
                self.last_seen = enemy["grid"], state["turn_serial"]
            # A dead merc is no longer assigned to their player.
            self.owned |= {tuple(identity) for identity in state["assigned"]}
            self.doors.update((door[0], door[2]) for door in state.get("doors", ()) if not any(door[3:4] + door[5:6]))   # no crates, no switches
            for merc in state["actors"]:
                if key(merc) in self.owned and merc["life"] < CONSCIOUS and key(merc) not in self.lost:
                    self.lost.add(key(merc))
                    self.record["mercs_down"].append({"merc": list(key(merc)), "life": merc["life"],
                                                      "turn": state["turn_serial"]})
            self.dead |= {key(actor) for actor in state["actors"]
                          if actor["life"] <= 0 and (key(actor) in self.owned or key(actor) in self.enemies)}
        self.record["enemies_seen"], self.record["enemies_down"] = len(self.enemies), len(self.down)
        self.record["dead"] = len(self.dead)
        if states[0]["in_combat"] and states[0]["turn_serial"] != self.turn:
            self.turn = states[0]["turn_serial"]
            self.record["turns"] += 1
        if states[0]["in_combat"] and not self.in_combat:
            self.shot_turn = self.busy_turn = self.record["turns"]
        self.in_combat = states[0]["in_combat"]

    def order(self, sender, verb, *arguments):
        """Give one order and wait for the server's answer: "applied", "stale" or "refused"; "not sent" when the
        client itself sees that it cannot be (too few points)."""
        kind = {"FIRE": "fire", "MOVE": "move", "RELOAD": "reload", "CROUCH": "crouch", "ENDTURN": "endturn",
                "SWAP": "swap", "PASS_INTERRUPT": "pass_interrupt", "DOOR": "door",
                "DOOR_ACTION": "door_action"}[verb]
        probe = self.probes[sender]
        reply = probe.receive(probe.send(verb, *arguments), (kind, "error"), self.answer_by, self.guard)
        if not reply.get("submitted"):
            self.refused(verb, "client")
            return "not sent"
        command = reply["command"]
        until = min(self.deadline, time.monotonic() + 60)
        while time.monotonic() < until:
            states = self.read()
            if self.won():
                return "applied"
            if states is None:
                time.sleep(0.05)
                continue
            final = answer(states[sender], command)
            if final:
                if final[0] == APPLIED:
                    return "applied"
                if final[0] == CANCELLED:   # an interrupt came before the shot
                    self.record["interrupted"] = self.record.get("interrupted", 0) + 1
                    return "interrupted"
                if final[1] in STALE:
                    return "stale"
                self.refused(verb, final[1])
                return "locked" if final[1] == DOOR_LOCKED else "refused"
            time.sleep(0.05)
        if time.monotonic() >= self.deadline:
            return "stale"   # the battle's time is up, which run() says
        raise SmokeFailure(f"{verb} {command} from client {sender + 1} never got its answer")

    def refused(self, verb, reason):
        name = f"{verb}:{reason}"
        self.record["refusals"][name] = self.record["refusals"].get(name, 0) + 1

    def shoot(self, sender, merc, enemies):
        """Fire the best shot at one of these enemies. False: none is worth it."""
        shot = best_shot([answer for enemy in enemies for answer in self.chances(sender, merc, enemy)],
                         {key(enemy) for enemy in enemies
                          if distance(self.columns, merc["grid"], enemy["grid"]) <= POINT_BLANK})
        if shot is None:
            return False
        enemy, aim, value = shot
        before = self.enemies.get(key(enemy), enemy["life"])
        result = self.order(sender, "FIRE", *key(merc), *key(enemy), aim)
        if result == "applied":
            self.record["shots"][sender] += 1
            self.busy_turn = self.shot_turn = self.record["turns"]
            self.settle()
            hit = self.enemies.get(key(enemy), before) < before
            self.record["hits"][sender] += hit
            self.record["chances"].append([value["chance"], int(hit)])
        return result in ("applied", "stale")

    def chances(self, sender, merc, enemy):
        """The server's chance and cost for this merc at this enemy, per aim level, as the aim cursor shows them."""
        probe, found, maximum = self.probes[sender], [], None
        for aim in range(MOST_AIM + 1):
            if maximum is not None and aim > maximum:
                break
            probe.receive(probe.send("CHANCE", *key(merc), *key(enemy), aim), "chance", self.answer_by, self.guard)
            until = time.monotonic() + 2
            while time.monotonic() < until:
                value = probe.receive(probe.send("CHANCE_ANSWER"), "chance_answer", self.answer_by, self.guard)
                if value["ready"]:
                    found.append((enemy, aim, value))
                    maximum = value["max_aim"]
                    break
                time.sleep(0.02)
        return found

    def settle(self, seconds=20):
        """Wait until the last order is done and both clients may order again, or the turn is over."""
        until = min(self.deadline, time.monotonic() + seconds)
        while time.monotonic() < until and not self.won():
            states = self.read()
            if states and not any(state["outstanding"] or state["commands_blocked"] for state in states):
                return states
            time.sleep(0.05)
        return None

    def walk(self, sender, merc, grid, columns):
        """Walk towards a grid. When that tile cannot be reached, try the ones around it."""
        for step in (0, 1, -1, columns, -columns, 2, -2, 2 * columns, -2 * columns):
            result = self.order(sender, "MOVE", *key(merc), grid + step)
            if result == "not sent":
                # In a fight stock's first click shows the path; the second one on the same tile walks.
                result = self.order(sender, "MOVE", *key(merc), grid + step)
            if result == "not sent":
                return False
            if result != "refused":
                self.record["walks"][sender] += result == "applied"
                self.busy_turn = self.record["turns"]
                return True
        return False

    def stand_still(self, sender, merc, still=0.6, within=30):
        """Wait until a walking merc stops; their state then, or None when the turn or the battle is over."""
        since, place = time.monotonic(), None
        until = min(self.deadline, time.monotonic() + within)
        while time.monotonic() < until and not self.won():
            states = self.read()
            if states:
                now = next((actor for actor in own_mercs(states[sender]) if key(actor) == key(merc)), None)
                if now is None or states[sender]["interrupt_phase"] or states[sender]["team"] != PLAYER_TEAM:
                    return None
                if (now["world_x"], now["world_y"]) != place:
                    since, place = time.monotonic(), (now["world_x"], now["world_y"])
                elif time.monotonic() - since > still:
                    return now
            time.sleep(0.05)
        return None

    def act(self, sender, state, merc, interrupt=False):
        """One order for one merc. False: nothing useful left for them this turn."""
        hand = merc["primary"]
        if hand["ammo_state"] and not hand["ammo_count"]:
            done = self.order(sender, "RELOAD", *key(merc))
            self.record["reloads"][sender] += done == "applied"
            if done in ("applied", "stale"):
                return True
            self.out.add(key(merc))     # nothing left to load it with: stay low and out of the way
        else:
            self.out.discard(key(merc))
        friends = {actor["grid"] for actor in state["actors"]
                   if actor["team"] == PLAYER_TEAM and actor["life"] > 0 and key(actor) != key(merc)}
        targets = [enemy for enemy in targets_for(state, merc)
                   if not friend_in_the_way(state["columns"], merc["grid"], enemy["grid"], friends)]
        if key(merc) not in self.out and self.shoot(sender, merc, targets[:3]):
            return True
        if interrupt or not state["in_combat"]:
            return False
        columns, stride = state["columns"], stride_for(merc["ap"])
        goal = targets[0]["grid"] if targets else self.last_seen[0] if self.last_seen else None
        # Nobody has had a shot for a while: a few tiles closer, then look again.
        if goal is not None and stride and key(merc) not in self.out and self.record["turns"] - self.shot_turn >= PATIENCE and \
                distance(columns, merc["grid"], goal) > CLOSE and \
                self.walk(sender, merc, towards(columns, merc["grid"], goal, stride), columns):
            now = self.stand_still(sender, merc)
            if now is None or now["grid"] != merc["grid"]:
                return now is not None
        # The enemy does not come and nobody sees them: a player looks from somewhere else.
        turns = self.record["turns"]
        if goal is not None and not targets and stride and key(merc) not in self.out and turns - self.busy_turn >= LOOK_AROUND:
            place = around(columns, state["rows"], goal, turns)
            if place is not None and self.walk(sender, merc, towards(columns, merc["grid"], place, stride), columns):
                self.record["looked_around"] = self.record.get("looked_around", 0) + 1
                self.stand_still(sender, merc)
                return False
        # Otherwise wait for the enemy, low and with points left to react.
        if merc["stance"] == STANDING:
            self.order(sender, "CROUCH", *key(merc))
            self.settle()
        return False

    def open_door(self, sender, merc, door):
        """Click on a door, as a player does: the first click walks there, the next one opens it. Only a door
        somebody sees can be clicked, so to another one the merc walks first. A locked one is kicked in. An order
        just when the merc turns or gets down is refused, so one refusal is not the end. Whoever is hurt by a
        door has found its trap: from then on it is disarmed first. A lock that holds against a few kicks is
        picked, if the merc carries a kit (stock refuses the pick to one who does not)."""
        kicks, picks, walks, refusals, life = 0, 0, 0, 0, merc["life"]
        for _ in range(5 + FORCE_TRIES + PICK_TRIES):
            result = self.order(sender, "DOOR", *key(merc), door)
            can_pick = key(merc) not in self.no_kit and picks < PICK_TRIES
            if result == "locked" and (kicks < FORCE_TRIES or can_pick):
                if door in self.trapped:
                    action, name = UNTRAP, "disarmed"
                    kicks += 1
                elif can_pick and kicks >= KICKS_FIRST:
                    action, name = LOCKPICK, "picks"
                    picks += 1
                else:
                    action, name = FORCE, "kicks"
                    kicks += 1
                self.trapped.discard(door)      # if it goes off again, the next try is for the trap again
                result = self.order(sender, "DOOR_ACTION", *key(merc), door, action)
                if action == LOCKPICK and result in ("refused", "not sent"):
                    self.no_kit.add(key(merc))
                    result = "stale"            # back to the boot
                self.record[name] = self.record.get(name, 0) + (result == "applied")
            if result == "not sent" and walks < 3:
                walks += 1
                result = "applied" if self.walk(sender, merc, door, self.columns) else "no way"
            if result == "refused" and not refusals:
                refusals, result = 1, "stale"
            if result not in ("applied", "stale"):
                return False    # it holds, or there is no way to it
            # Getting down and turning come before the first step: that is not yet the arrival.
            now = self.stand_still(sender, merc, still=2, within=90)
            if now is None:
                return False
            if now.get("life", life) < life:
                self.trapped.add(door)
                if now["life"] < HURT:
                    return False    # somebody else's turn
            life = now.get("life", life)
            if self.doors.get(door):
                self.record["doors"] += 1
                return True
        return False

    def search(self, states):
        """Nobody is fighting: everyone walks on to the nearest part of the sector nobody has looked at."""
        columns, middles = states[0]["columns"], cells(states[0]["columns"], states[0]["rows"])
        mercs = [(sender, merc) for sender, state in enumerate(states) for merc in own_mercs(state)]
        first = self.lead % len(mercs) if mercs else 0
        mercs = mercs[first:] + mercs[:first]
        for _, merc in mercs:
            self.looked |= {cell for cell, middle in middles.items()
                            if distance(columns, merc["grid"], middle) <= SEEN_WITHIN}
        cell = next_cell(columns, middles, self.looked | self.closed_off, mercs[0][1]["grid"])
        self.searched += 1
        left = {door for door, when in self.tried.items() if self.searched - when < DOOR_AGAIN}
        door = next_door(columns, self.doors, left, [merc["grid"] for _, merc in mercs])
        if door and (cell is None or door[0] <= distance(columns, mercs[0][1]["grid"], middles[cell]) + CELL):
            self.tried[door[2]] = self.searched
            # The nearest merc may not get there: stock wants the opener on one tile, and a teammate may stand on it
            # (two mercs can be equally near). Then the next nearest tries.
            for index in sorted(range(len(mercs)), key=lambda i: (distance(columns, mercs[i][1]["grid"], door[2]), i))[:3]:
                if self.open_door(*mercs[index], door[2]):
                    self.closed_off.clear()     # there may be a way now
                    break
            return
        if cell is None:
            self.looked.clear()
            self.closed_off.clear()
            self.tried.clear()
            return
        for offset, (sender, merc) in enumerate(mercs):
            if not self.walk(sender, merc, middles[cell] + offset, columns) and not offset:
                self.closed_off.add(cell)   # water, or behind a closed door
                # Or a teammate stands in this merc's way (in a doorway, say): somebody else goes first next time.
                self.lead += 1
                return
        # Until they stop, or somebody sees an enemy.
        still, places = time.monotonic(), None
        until = min(self.deadline, time.monotonic() + 90)
        while time.monotonic() < until and not self.won():
            states = self.read()
            if not states:
                time.sleep(0.1)
                continue
            if states[0]["in_combat"] or any(visible_enemies(state) for state in states):
                return
            current = [actor["grid"] for state in states for actor in own_mercs(state)]
            if current != places:
                still, places = time.monotonic(), current
            elif time.monotonic() - still > 3:
                break
            time.sleep(0.1)
        self.looked.add(cell)

    def close_talk(self):
        """A line an NPC opens stock's talk panel with (Elliot's in the palace's basement) holds the game, as in single
        player, until a player closes it: the one who may, with Done, once the line is spoken. True if it closed one."""
        if time.monotonic() - self.talk_checked < 1:
            return False
        self.talk_checked = time.monotonic()
        records = conversations(self.probes, self.guard, self.answer_by)
        if not all(record["ready"] for record in records) or not records[0]["conversation"] or records[0]["speaking"]:
            return False
        closer = next((index for index, record in enumerate(records) if record["answerable"]), None)
        if closer is None:
            return False
        answer_talk(self.probes[closer], self.guard, records[0]["conversation"], 0, 30)
        self.record["talks"].append(records[0]["npc_profile"])
        return True

    def interrupt(self, states):
        serial = states[0]["interrupt_serial"]
        if serial != self.open_interrupt[0]:
            self.open_interrupt = (serial, time.monotonic())
        elif time.monotonic() - self.open_interrupt[1] > INTERRUPT_SECONDS:
            raise SmokeFailure(f"interrupt {serial} is still open after {INTERRUPT_SECONDS} s: {json.dumps(self.record)}")
        # An enemy who interrupts may offer the players a surrender (stock's YES/NO box) and waits for the answer.
        if states[0]["team"] != PLAYER_TEAM and \
                answer_if_offered(self.probes, self.guard, self.answer_by, "continue-fighting", self.record):
            return
        if any(state["commands_blocked"] for state in states):   # a shot or a line of somebody's; no order counts yet
            time.sleep(0.05)
            return
        waiting = [sender for sender, state in enumerate(states)
                   if any(merc["interrupt_eligible"] for merc in own_mercs(state))]
        if (self.idle_player or self.leave) and len(waiting) == 1 and not any(entry[0] == serial for entry in self.passed):
            (self.quit_in if self.leave else self.wait_out)(serial, waiting[0])
            return
        for sender, state in enumerate(states):
            for merc in own_mercs(state):
                if not merc["interrupt_eligible"] or (serial, key(merc)) in self.passed:
                    continue
                if merc["ap"] > 0 and self.act(sender, state, merc, interrupt=True):
                    return
                # Only a pass the server took is one; any other is given again.
                if self.order(sender, "PASS_INTERRUPT", *key(merc), serial) == "applied":
                    self.passed.add((serial, key(merc)))
                    self.record["passes"] += 1
                else:
                    time.sleep(0.1)
                return

    def quit_in(self, serial, gone):
        """The player `gone` quits during interrupt `serial`: the server passes it before their mercs are lent out."""
        guard, other = self.leave(gone), 1 - gone
        left = time.monotonic()
        while time.monotonic() - left < LENT_SECONDS:
            state = _states([self.probes[other]], self.answer_by, guard)[0]
            if state["interrupt_phase"] != 2 or state["interrupt_serial"] != serial:
                break
            time.sleep(0.2)
        else:
            raise SmokeFailure(f"interrupt {serial} still waits for a player who quit {LENT_SECONDS} s ago")
        waited = time.monotonic() - left
        if waited < GONE_SECONDS - 5 or "[dedicated] interrupt passed for an offline player:" not in log_text(self.server):
            raise SmokeFailure(f"the interrupt ended after {waited:.0f} s, but not through the server's pass")
        self.record["gone"] = {"interrupt": serial, "player": gone, "waited": round(waited)}
        self.leave = None
        self.record["outcome"] = "one player quit"

    def wait_out(self, serial, idle):
        """The player `idle` does nothing with interrupt `serial`: the other one's D ends it, but not in the first minute."""
        other = 1 - idle

        def unanswered():
            return [query(probe, "CAMPAIGN", "campaign", self.answer_by, self.guard).get("interrupt_unanswered")
                    for probe in self.probes]

        def press():
            reply = self.probes[other].receive(self.probes[other].send("TACTICAL_KEY", "D"), ("tactical_key", "error"),
                                               self.answer_by, self.guard)
            if not reply.get("queued"):
                raise SmokeFailure(f"D was not queued: {reply}")

        def open_still():
            state = _states(self.probes, self.answer_by, self.guard)[other]
            return state["interrupt_phase"] == 2 and state["interrupt_serial"] == serial

        seen = time.monotonic()
        if unanswered() != [False, False]:
            raise SmokeFailure("the server gives the interrupt up at once")
        press()                     # too early: nothing may happen
        while unanswered() != [True, True]:
            if not open_still():
                raise SmokeFailure(f"interrupt {serial} ended after {time.monotonic() - seen:.0f} s with nobody passing it")
            if time.monotonic() - seen > IDLE_SECONDS + 15:
                raise SmokeFailure(f"the server still waits for the idle player after {time.monotonic() - seen:.0f} s")
            time.sleep(0.5)
        waited = time.monotonic() - seen
        if waited < IDLE_SECONDS - 5:
            raise SmokeFailure(f"the player had only {waited:.0f} s")
        time.sleep(1)
        told = [json.dumps(probe.receive(probe.send("MESSAGES"), ("messages", "error"), self.answer_by, self.guard)).count(IDLE_LINE)
                for probe in self.probes]
        if not told[other] or told[idle]:
            raise SmokeFailure(f"the line about D shows {told} times for the players; {other} waits for {idle}")
        press()
        until = time.monotonic() + 20
        while open_still():
            if time.monotonic() > until:
                raise SmokeFailure(f"D did not end interrupt {serial}")
            time.sleep(0.1)
        if "[dedicated] interrupt passed for an idle player:" not in log_text(self.server):
            raise SmokeFailure("the interrupt ended, but not through the server's pass for the idle player")
        self.record["idle"] = {"interrupt": serial, "idle_player": idle, "waited": round(waited), "told": told}
        self.idle_player = False
        self.stop_when = lambda state, record: True

    def play_turn(self, states):
        turn = states[0]["turn_serial"]
        # The players take turns: whoever has fired least goes first.
        for sender in sorted((0, 1), key=lambda index: self.record["shots"][index]):
            for merc in own_mercs(states[sender]):
                if (turn, key(merc)) in self.spent:
                    continue
                if not self.act(sender, states[sender], merc):
                    self.spent.add((turn, key(merc)))
                return
        for sender, state in enumerate(states):
            for merc in own_mercs(state):
                self.order(sender, "ENDTURN", *key(merc))
                return

    def run(self):
        while time.monotonic() < self.deadline:
            if "gone" in self.record:
                return self.record
            if self.won():
                self.record["outcome"] = "won"
                return self.record
            states = self.read()
            if states is None or any(state["outstanding"] for state in states):
                time.sleep(0.05)
                continue
            if not any(own_mercs(state) for state in states):
                self.record["outcome"] = "lost"
                return self.record
            if self.close_talk():
                continue
            first = states[0]
            fighting = first["turn_based"] and first["in_combat"]
            if self.stop_when is not None and not any(state["commands_blocked"] for state in states) and \
                    self.stop_when(first, self.record):
                self.stop_when, self.states = None, states
                return self.record
            if first["turn_serial"] != states[1]["turn_serial"] or first["interrupt_serial"] != states[1]["interrupt_serial"]:
                time.sleep(0.05)
            elif fighting and first["interrupt_phase"] == 2:
                self.interrupt(states)
            elif fighting and first["team"] != PLAYER_TEAM:
                answer_if_offered(self.probes, self.guard, self.answer_by, "continue-fighting", self.record)
                time.sleep(0.1)
            elif first["interrupt_phase"] or any(state["commands_blocked"] for state in states):
                time.sleep(0.05)
            elif fighting:
                if self.record["turns"] - self.busy_turn > STANDOFF:
                    raise SmokeFailure(f"a standoff: nobody shot or walked for {STANDOFF} turns: {json.dumps(self.record)}")
                self.play_turn(states)
            elif any(visible_enemies(state) for state in states):
                if not any(self.act(sender, state, merc) for sender, state in enumerate(states) for merc in own_mercs(state)[:1]):
                    self.search(states)
            else:
                self.search(states)
        raise SmokeFailure(f"the battle did not end in time: {json.dumps(self.record)}")


def items_on_the_way(fight):
    """In the players' turn a merc sets out farther than their points reach. On the next one they change what they
    hold and change it back, and stay where they were halted. Returns what was seen."""
    def players_turn(after=0):
        fight.stop_when = stop_in_turn(after + 1)
        fight.run()
        if fight.record["outcome"]:
            raise SmokeFailure(f"the battle was over before the merc was halted: {json.dumps(fight.record)}")
        return fight.states

    states = players_turn()
    until = min(fight.deadline, time.monotonic() + 20)
    while (choice := _candidate(states)) is None:
        if time.monotonic() > until:
            raise SmokeFailure("no merc holds one thing and carries another to swap it with")
        states = fight.settle() or states
    sender, identity, pocket, _, _ = choice
    merc = next(actor for actor in own_mercs(states[sender]) if key(actor) == identity)
    columns, rows = states[0]["columns"], states[0]["rows"]
    goal = towards(columns, merc["grid"], rows // 2 * columns + columns // 2, FAR_WALK)
    if not fight.walk(sender, merc, goal, columns):
        raise SmokeFailure("the merc could not set out")
    fight.stand_still(sender, merc)
    for player, state in enumerate(fight.settle() or states):
        for other in own_mercs(state)[:1]:
            fight.order(player, "ENDTURN", *key(other))
    states = players_turn(fight.record["turns"])
    halted = next((actor for actor in own_mercs(states[sender]) if key(actor) == identity), None)
    if halted is None or halted["grid"] == merc["grid"] or distance(columns, halted["grid"], goal) <= 2:
        raise SmokeFailure(f"the merc was not halted on the way: from {merc['grid']} to {goal}, now {halted}")
    seen = {"merc": list(identity), "from": merc["grid"], "to": goal, "halted_at": halted["grid"],
            "animation": halted["animation"], "swaps": []}
    for _ in range(2):      # out of the hand, and back
        before = _inventories(states)[sender][identity]
        result = fight.order(sender, "SWAP", *identity, HAND, pocket, before["revision"])
        if result == "stale":
            before = _inventories(fight.settle())[sender][identity]
            result = fight.order(sender, "SWAP", *identity, HAND, pocket, before["revision"])
        if result != "applied":
            raise SmokeFailure(f"a merc halted on the way may not change what they hold: {result} {fight.record['refusals']}")
        held, kept = before["slots"][HAND]["item"], before["slots"][pocket]["item"]
        until = time.monotonic() + 10
        while time.monotonic() < until:
            states = fight.settle() or states
            slots = _inventories(states)[sender][identity]["slots"]
            if (slots[HAND]["item"], slots[pocket]["item"]) == (kept, held):
                break
            time.sleep(0.1)
        else:
            raise SmokeFailure("the swap was accepted but the player's view did not change")
        time.sleep(2)
        states = fight.settle() or states
        now = next(actor for actor in own_mercs(states[sender]) if key(actor) == identity)
        if now["grid"] != halted["grid"]:
            raise SmokeFailure(f"the merc walked on after the swap: {halted['grid']} to {now['grid']}")
        seen["swaps"].append({"held": held, "now_held": kept, "ap": now["ap"], "animation": now["animation"]})
    return seen


def stop_in_turn(turn):
    """The players' turn `turn` or a later one, outside an interrupt."""
    return lambda state, record: record["turns"] >= turn and state["in_combat"] and state["turn_based"] and \
        state["team"] == PLAYER_TEAM and not state["interrupt_phase"]


def stop_after_a_death(state, record):
    """The players' turn, and somebody lies dead: a body stays on the map for days."""
    return record["dead"] > 0 and stop_in_turn(1)(state, record)


def stop_in_real_time(state, record):
    """The battle had turns and has none now, though the sector is not won."""
    return record["turns"] > 0 and not state["in_combat"]


def main(argv=None):
    args = parse_arguments(argv)
    server_exe, client_exe = (path.resolve(strict=True) for path in (args.server_executable, args.client_executable))
    if server_exe.name.startswith("full_engine_coop"):
        raise SmokeFailure("the fought battle needs the shipping server, not a test program")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-fought-battle-"))
    print(f"Installed fought battle logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "unseeded_starter_battle", "seeded_native_fixture": False,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    for name in [name for name in environment if name.startswith("JA2_COOP_")]:
        environment.pop(name)
    # Read-only: the server also logs why it refuses a walk.
    environment["JA2_COOP_MOVE_DIAGNOSTIC"] = "1"
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(server_exe, run / "server-state", port, "new"), run / "server",
                                  environment)
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = start_clients(supervisor, client_exe, run, port, environment)
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients)
        before = checkpoint_record(run / "server-state")
        battle = evidence["battle"] = {}
        started = time.monotonic()
        fight = Fight([_Probe(client) for client in clients], guard, server, args.battle_seconds, battle)
        if args.items_on_the_way:
            seen = evidence["items_on_the_way"] = items_on_the_way(fight)
            evidence["passed"] = True
            print(f"PASS: a merc sent from {seen['from']} to {seen['to']} and halted at {seen['halted_at']} changed what "
                  f"they hold and changed it back on the next turn.", flush=True)
            return 0
        if args.player_gone:
            def leave(index):
                supervisor.stop(clients[index], expected_exit=0, timeout_seconds=30)
                return qualification_guard(server, [clients[1 - index]])
            fight.leave = leave
            fight.run()
            if "gone" not in battle:
                raise SmokeFailure(f"the battle ended without an interrupt of one player alone: {json.dumps(battle)}")
            evidence["passed"] = True
            print(f"PASS: one player quit during interrupt {battle['gone']['interrupt']}; the server let it pass after "
                  f"{battle['gone']['waited']} s.", flush=True)
            return 0
        if args.idle_player:
            fight.idle_player = True
            fight.run()
            if "idle" not in battle:
                raise SmokeFailure(f"the battle ended without an interrupt of one player alone: {json.dumps(battle)}")
            idle = evidence["idle"] = battle["idle"]
            evidence["passed"] = True
            print(f"PASS: one player did nothing with interrupt {idle['interrupt']}; after {idle['waited']} s the other was "
                  f"told, and their D let it pass (an earlier D had done nothing).", flush=True)
            return 0
        if args.stop_at_turn or args.stop_after_a_death or args.stop_in_real_time:
            fight.stop_when = stop_in_turn(args.stop_at_turn) if args.stop_at_turn else \
                stop_after_a_death if args.stop_after_a_death else stop_in_real_time
            fight.run()
            if battle["outcome"]:
                raise SmokeFailure(f"the battle was over before the stop: {json.dumps(battle)}")
            # Enemies walk on in real time until the stop starts a turn; mercs stay.
            saved = {slot: value for slot, value in battle_view(fight.states[0]).items()
                     if not args.stop_in_real_time or any(slot == merc for merc, _ in fight.owned)}
            evidence["stop"] = {"turn": battle["turns"], "in_combat": fight.states[0]["in_combat"],
                                "mercs_down": len(battle["mercs_down"]), "enemies_down": battle["enemies_down"],
                                "dead": battle["dead"],
                                "checkpoint": stop_and_save_battle(supervisor, server, clients, run)}
            RUN_ROOT_SOURCES[str(run)] = (ja2_ini, configuration, roots)
            server, clients, probes, guard, _, _ = resume_battle(
                supervisor, server_exe, client_exe, run, environment, timeout, "server-resumed", saved)
            print(f"Resumed in turn {battle['turns']}.", flush=True)
            fight.resume(probes, guard, server)
        fight.run()
        battle["seconds"] = round(time.monotonic() - started)
        if battle["outcome"] != "won":
            raise SmokeFailure(f"the players {battle['outcome']} the battle: {json.dumps(battle)}")
        if not all(battle["shots"]):
            raise SmokeFailure(f"only one player fought: {json.dumps(battle)}")
        supervisor.stop(server, expected_exit=0, timeout_seconds=150)
        if not stop_sequence_ok(log_text(server)):
            raise SmokeFailure("the stop in the won sector did not return to the map and save")
        for client in clients:
            halt(client)
        final = evidence["final_checkpoint"] = checkpoint_record(run / "server-state")
        if final["generation"] <= before["generation"] or final["save_header"]["world_loaded"]:
            raise SmokeFailure("no newer map save after the won battle")
        evidence["passed"] = True
        resumed = "" if "stop" not in evidence else \
            f" after a stop in {'turn' if evidence['stop']['in_combat'] else 'real time after turn'} {evidence['stop']['turn']}"
        print(f"PASS: the players won the starter battle by fighting{resumed}: {battle['enemies_down']} enemies down in "
              f"{battle['turns']} turns; shots {battle['shots']}, hits {battle['hits']}, reloads {battle['reloads']}; "
              f"mercs down {len(battle['mercs_down'])}; saved as checkpoint {final['generation']}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed fought battle failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "fought-battle-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")
        print(f"evidence: {run / 'fought-battle-evidence.json'}", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
