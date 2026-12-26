#!/usr/bin/env python3
"""Installed loot on furniture: a click takes it from a table or a container.

Two clients win the starter battle (seeded) and stay in A9. The test host lays a
first-aid kit and a knife on the nearest table (--mode table), in the cupboard
that stands open in room 28 (--mode open) or in the nearest closed container a
merc can walk to (--mode closed, or --mode locked with a lock on it), through
stock's own AddItemToPool. The merc's player then uses the mouse alone:

1. The marker floats at the height of the furniture, so the ground tile under it
   is another one. The hand shows there at once, without stock's pause for loot
   on the floor.
2. One click: the merc walks to the tile stock has a merc stand on for this
   furniture, stops beside it and takes the first item.
3. A click on the picture of the furniture, off the marker, takes the second
   item without a step.

Afterwards nothing is left there for either player, and the merc carries exactly
one more of each.

With --mode closed the merc first walks into the crate's room, because neither
client hears of a crate under a roof nobody has looked under. A click on the
crate's picture, over another ground tile, then walks the merc up to it and opens
it. Both clients draw it open and hear that it holds something to take. The merc
takes both items without a step, and a last click closes the empty crate on both
clients. Until it is open, nobody hears what lies in it.

With --mode locked the same click brings the merc to the crate and opens stock's
door menu there. Its Lockpick row picks the lock, in as many tries as stock's
rolls take, and stock then opens the crate.

With --mode owned the things on the table belong to somebody with a name who can
see the merc there. Nothing says so. The first click takes one, a second later
the owner reacts as in stock, and the game goes on for both players.

With --mode money two piles of money lie on the table. The merc carries them as
one. The player then opens the merc's panel, holds the money and clicks stock's
money button. Stock's question names the amount; NO leaves everything as it was,
YES puts the money into the account both players share. With nothing held the
same button then opens stock's money box: $1000, $100 and $10 count up and down, a
right-click beside them takes nothing, and Done pays the merc exactly that much
out of the account. A right-click on that money splits part of it off.

Queued mouse input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_attach import select_merc
from full_engine_coop_installed_auto_bandage import wait_ui
from full_engine_coop_installed_campaign import paired_query, qualification_guard
from full_engine_coop_installed_cursor import click, cursor_of, mouse_at, wait_selected
from full_engine_coop_installed_door_actions import door_menu, near_door_tiles, owner_of, pick_lock, picture_of
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_hover import actor_screen, inside
from full_engine_coop_installed_movement import _Probe, _actor, _states
from full_engine_coop_installed_npc_dialogue import wait_inventory_ui, walk_onto
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
SEEDED = re.compile(r"\[co-op entry test\] furniture loot seeded: mode=(table|open|closed|locked|owned|money); actor=(\d+):(\d+); tile=(\d+); "
                    r"action=(\d+); height=(\d+); items=(\d+),(\d+)(?:; near=(\d+))?")
HANDS = (12, 13)        # FullEngineCoopClientCursor::Pickup, PickupCombat
DOOR_HAND = (7,)        # FullEngineCoopClientCursor::Door
TAKEABLE = 1            # TacticalContainerContents::Takeable
HAND_WITHIN = 1.0       # seconds; stock's hand over the floor waits 1.5
MONEY = 5               # CoopInventoryStatusKind::Money
AMOUNTS = (450, 300)    # what the test host lays down for --mode money
QUESTION = "Are you sure you want to deposit the %s into your account?"
MARKER_RADIUS = 8       # tiles: near enough to see, and to walk with one click


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--mode", choices=("table", "open", "closed", "locked", "owned", "money"), default="table")
    parser.add_argument("--timeout-seconds", type=float, default=240)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def parse_seed(text):
    """The host's line about the loot it laid down, or None."""
    match = SEEDED.search(text)
    if not match:
        return None
    values = [int(value) for value in match.groups()[1:8]]
    seed = {"mode": match.group(1), "actor": tuple(values[:2]), "tile": values[2], "action": values[3],
            "height": values[4], "items": values[5:]}
    if match.group(9):
        seed["near"] = int(match.group(9))
    return seed


def steps(columns, a, b):
    """Rows and columns between two tiles."""
    return abs(a // columns - b // columns), abs(a % columns - b % columns)


def inventory_of(state, identity):
    matches = [entry for entry in state["inventories"] if tuple(entry["actor"]) == tuple(identity)]
    if len(matches) != 1:
        raise SmokeFailure(f"the client holds {len(matches)} inventories of merc {identity}")
    return matches[0]


def carried(inventory, items):
    """How many of each item the merc carries."""
    return [sum(slot["count"] for slot in inventory["slots"] if slot["item"] == item) for item in items]


def private_marker(inventory, tile):
    matches = [marker for marker in inventory["nearby_loot"]["markers"] if marker["grid"] == tile]
    return matches[0] if matches else None


def wait_marker(probe, guard, deadline, tile, wanted, what):
    """The drawn marker on `tile` once `wanted(marker)` holds."""
    until, reply = min(deadline, time.monotonic() + 20), {}
    while time.monotonic() < until:
        reply = probe.receive(probe.send("LOOT_UI"), ("loot_ui", "error"), deadline, guard)
        for marker in reply.get("markers", []):
            if marker["grid"] == tile and wanted(marker):
                return marker
        time.sleep(0.1)
    raise SmokeFailure(f"{what}: {json.dumps(reply)[:600]}")


def hand_at(probe, guard, deadline, point, hands=HANDS):
    """Seconds until the hand shows with the mouse on `point`."""
    started = time.monotonic()
    mouse_at(probe, guard, deadline, *point)
    seen = None
    while time.monotonic() - started < HAND_WITHIN:
        seen = cursor_of(probe, guard, deadline)
        if seen in hands:
            return round(time.monotonic() - started, 2)
        time.sleep(0.05)
    raise SmokeFailure(f"the mouse on the furniture at {point} shows cursor {seen}, not the hand")


def clear_points(points, boxes, margin=4, taller=24):
    """The points no drawn person covers: a person under the mouse comes before the furniture, as in stock. A merc
    who bent down for something stands up again: `taller` pixels above the box stay free too."""
    grown = [(box[0] - margin, box[1] - taller, box[2] + margin, box[3] + margin) for box in boxes]
    return [point for point in points if not any(inside(point, box) for box in grown)]


def crate_of(state, tile):
    """(open, contents) of the crate the snapshot lists on `tile`, or None."""
    for door in state.get("doors", []):
        if door[0] == tile and door[3]:
            return door[2], door[4]
    return None


def people_boxes(probe, guard, deadline, state):
    drawn = [actor_screen(probe, guard, deadline, (actor["slot"], actor["inc"])) for actor in state["actors"]]
    return [reply["box"] for reply in drawn if reply]


def picture_point(probe, guard, deadline, state, tile):
    """A point on the crate's picture, over another ground tile and clear of people."""
    picture = picture_of(probe, guard, deadline, tile)
    points = clear_points(picture.get("points", []), people_boxes(probe, guard, deadline, state))
    if not points:
        raise SmokeFailure(f"no point on the crate's picture is clear of people: {picture}")
    return points[len(points) // 2]


def wait_crate(probes, guard, deadline, tile, wanted, what, within=60):
    """Both states once both snapshots list the crate as `wanted` and both clients draw it so."""
    until, seen, drawn = min(deadline, time.monotonic() + within), None, None
    while time.monotonic() < until:
        states = _states(probes, deadline, guard)
        seen = [crate_of(state, tile) for state in states]
        if all(crate == wanted for crate in seen) and not any(state["outstanding"] for state in states):
            drawn = [picture_of(probe, guard, deadline, tile) for probe in probes]
            if all(picture["found"] and picture["open"] == wanted[0] for picture in drawn):
                return states, [picture["image"] for picture in drawn]
        time.sleep(0.1)
    raise SmokeFailure(f"{what}: the clients list {seen}, not {wanted}, and draw {drawn}; "
                       f"receipts {[state.get('receipt') for state in states]}")


def select_and_look(probe, guard, deadline, seed):
    """Selects the merc by its face and looks at the furniture."""
    portrait = probe.receive(probe.send("PORTRAIT_POINT", *seed["actor"]), ("portrait_point", "error"), deadline, guard)
    if not portrait.get("found"):
        raise SmokeFailure(f"the TEAM panel does not show the merc's face: {portrait}")
    click(probe, guard, deadline, *portrait["point"], "LEFT")
    wait_selected(probe, guard, deadline, lambda selected: selected == seed["actor"])
    if not probe.receive(probe.send("CENTER", seed["tile"]), ("center", "error"), deadline, guard).get("centred"):
        raise SmokeFailure("the camera could not look at the furniture")
    time.sleep(0.5)


def closed_crate(probes, guard, timeout, owner, seed, evidence, server):
    """--mode closed and --mode locked: find the crate, open it, empty it, close it."""
    deadline = time.monotonic() + timeout
    probe, tile = probes[owner], seed["tile"]
    states = _states(probes, deadline, guard)
    columns = states[0]["columns"]
    evidence["listed_before_the_room"] = [crate_of(state, tile) for state in states]
    evidence["walked_near"] = walk_onto(probes, guard, owner, _actor(states[owner], seed["actor"]), [seed["near"]],
                                        timeout, "the merc could not walk into the crate's room")
    states, closed_images = wait_crate(probes, guard, deadline, tile, (False, 0), "the crate in the seen room")
    marked = [inventory["actor"] for state in states for inventory in state["inventories"] if private_marker(inventory, tile)]
    if marked:
        raise SmokeFailure(f"mercs {marked} already see what lies in the closed crate")
    before = carried(inventory_of(states[owner], seed["actor"]), seed["items"])
    select_and_look(probe, guard, deadline, seed)

    # One click on the picture: the walk, and the crate opens for both. A locked one brings up stock's menu first.
    point = picture_point(probe, guard, deadline, states[owner], tile)
    evidence["hand_after"] = [hand_at(probe, guard, deadline, point, DOOR_HAND)]
    click(probe, guard, deadline, *point, "LEFT")
    opened = "opened it on both clients"
    if seed["mode"] == "locked":
        menu = door_menu(probe, guard, deadline, tile, within=60)
        states = _states(probes, deadline, guard)
        if [crate_of(state, tile) for state in states] != [(False, 0)] * 2:
            raise SmokeFailure("the locked crate opened, or tells what lies in it, before anybody picked its lock")
        evidence["attempts"], evidence["transient"] = [], []
        pick_lock(probes, guard, deadline, server, owner, tile, picture_point(probe, guard, deadline, states[owner], tile),
                  menu, evidence)
        opened = (f"brought up stock's door menu there, whose Lockpick row opened the lock in {len(evidence['attempts'])} "
                  f"attempt(s) and the crate on both clients")
    states, open_images = wait_crate(probes, guard, deadline, tile, (True, TAKEABLE), "the crate after one click")
    beside = _actor(states[owner], seed["actor"])["grid"]
    if steps(columns, beside, tile) not in ((0, 1), (1, 0)):
        raise SmokeFailure(f"the merc opened the crate from tile {beside}, not from beside {tile}")
    if any(shown == hidden for shown, hidden in zip(open_images, closed_images)):
        raise SmokeFailure(f"the open crate still has the picture of the closed one: {closed_images}, {open_images}")
    evidence["opened"] = {"from": seed["near"], "beside": beside, "images": [closed_images, open_images]}

    # What lies in it, one click each, without a step.
    for taken in (1, 2):
        wait_marker(probe, guard, deadline, tile, lambda entry: entry["in_reach"], "the open crate shows nothing in reach")
        point = picture_point(probe, guard, deadline, states[owner], tile)
        evidence["hand_after"].append(hand_at(probe, guard, deadline, point))
        click(probe, guard, deadline, *point, "LEFT")
        if taken == 1:
            choose_first(probe, guard, deadline, 2)
        states, now = wait_taken(probes, guard, deadline, owner, seed, before, taken)
    if [after - old for after, old in zip(now, before)] != [1, 1]:
        raise SmokeFailure(f"the merc carries {now} of {seed['items']}, {before} before: not one more of each")
    states, _ = wait_crate(probes, guard, deadline, tile, (True, 0), "the emptied crate")

    # An empty one closes again.
    point = picture_point(probe, guard, deadline, states[owner], tile)
    evidence["hand_after"].append(hand_at(probe, guard, deadline, point, DOOR_HAND))
    click(probe, guard, deadline, *point, "LEFT")
    states, images = wait_crate(probes, guard, deadline, tile, (False, 0), "the crate after the last click")
    if images != closed_images or _actor(states[owner], seed["actor"])["grid"] != beside:
        raise SmokeFailure(f"the closed crate looks different ({images}, {closed_images} before) or the merc moved")
    evidence["closed_again"] = {"carried": now, "images": images}
    return (f"one click on the {seed['mode']} crate on tile {tile} walked the merc from {seed['near']} to {beside} and "
            f"{opened}; two more took both items and a last one closed it again")


def choose_first(probe, guard, deadline, pile):
    """Of a pile of `pile` things stock's pickup menu asks which: takes the first one."""
    def lists(predicate, what, within=20):
        return wait_ui(probe, guard, deadline, lambda value: predicate(value["item_lists"]), what, within)["item_lists"]
    # It comes up once the merc has walked there.
    menu = lists(lambda now: now["pile"] == pile and now["lines"], f"stock's pickup menu for {pile} things", 60)
    if len(menu["lines"]) != min(pile, 6) or any(line[2] for line in menu["lines"]):
        raise SmokeFailure(f"the pickup menu does not show the pile with nothing chosen: {menu}")
    click(probe, guard, deadline, *menu["lines"][0][3:], "LEFT")
    menu = lists(lambda now: now["lines"] and now["lines"][0][2], "the first line chosen")
    click(probe, guard, deadline, *menu["buttons"][0], "LEFT")
    lists(lambda now: now["pile"] == 0, "the pickup menu closed after OK")


def wait_taken(probes, guard, deadline, owner, seed, before, taken):
    """Both clients' states once the merc carries `taken` more items than `before`."""
    until, now = min(deadline, time.monotonic() + 60), None
    while time.monotonic() < until:
        states = _states(probes, deadline, guard)
        now = carried(inventory_of(states[owner], seed["actor"]), seed["items"])
        if sum(now) - sum(before) == taken and states[owner]["outstanding"] == 0:
            return states, now
        time.sleep(0.1)
    raise SmokeFailure(f"the merc carries {now} of {seed['items']}, {before} before, and {taken} more were clicked; "
                       f"it stands on {_actor(states[owner], seed['actor'])['grid']}, receipt {states[owner].get('receipt')}")


def owner_reaction(probes, guard, server, deadline):
    """--mode owned: the owner's reaction, and ten more seconds in which both clients keep up with the server."""
    wait_for_marker(server, "[co-op entry test] owner reacted:", 30)
    line = re.search(r"\[co-op entry test\] (owner reacted: [^\n]*)", log_text(server)).group(1)
    if "waited=1" not in line:
        raise SmokeFailure(f"the owner reacted without the check that waits a second: {line}")
    seen, until = [], min(deadline, time.monotonic() + 10)
    while time.monotonic() < until:
        states = _states(probes, deadline, guard)
        now = [[state["in_combat"], state["team"], state["revision"]] for state in states]
        if not seen or seen[-1] != now:
            seen.append(now)
        time.sleep(0.2)
    if seen[-1][0][:2] != seen[-1][1][:2] or seen[-1][0][2] <= seen[0][0][2]:
        raise SmokeFailure(f"the clients disagree or stand still after the owner's reaction: {seen[0]} {seen[-1]}")
    return {"line": line, "states": [seen[0], seen[-1]]}


def purse(inventory):
    """(slot, amount) of all the money the merc carries."""
    return [(slot["slot"], slot["resource_total"]) for slot in inventory["slots"] if slot["status_kind"] == MONEY]


def balances(probes, deadline, guard):
    return [reply.get("balance") for reply in paired_query(probes, "ECONOMY", "economy", deadline, guard)]


def wait_purse(probes, guard, deadline, owner, seed, amount):
    """Both states once the merc carries `amount` in one place."""
    until, now = min(deadline, time.monotonic() + 60), None
    while time.monotonic() < until:
        states = _states(probes, deadline, guard)
        now = purse(inventory_of(states[owner], seed["actor"]))
        if [entry[1] for entry in now] == ([amount] if amount else []) and states[owner]["outstanding"] == 0:
            return states, now
        time.sleep(0.1)
    raise SmokeFailure(f"the merc carries {now}, not {amount} in one place; receipt {states[owner].get('receipt')}")


def pay_in(probes, guard, timeout, owner, seed, slot, amount, evidence):
    """Holds the money, clicks stock's money button and answers NO, then YES."""
    deadline = time.monotonic() + timeout
    probe, merc = probes[owner], tuple(seed["actor"])
    start = balances(probes, deadline, guard)
    if start[0] != start[1] or not isinstance(start[0], int):
        raise SmokeFailure(f"the players do not read one account: {start}")
    select_merc(probe, guard, merc, len(_states(probes, deadline, guard)[owner]["assigned"]), timeout)
    closed = wait_inventory_ui(probe, guard, lambda ui: not ui["open"] and ui["outstanding"] == 0 and
                               tuple(ui["actor"]) == merc, timeout, "the merc's closed panel")
    reply = probe.receive(probe.send("INVENTORY_INPUT", 1, *merc, 0xFFFF, closed["inventory_revision"]),
                          ("inventory_input", "error"), deadline, guard)
    if not reply.get("queued"):
        raise SmokeFailure(f"` was not queued: {reply}")
    asked = []
    for answer in ("NO", "YES"):
        ui = wait_inventory_ui(probe, guard, lambda ui: ui["open"] and ui["outstanding"] == 0 and
                               tuple(ui["actor"]) == merc, timeout, "the merc's open panel")
        revision = ui["inventory_revision"]
        if ui["source"] != slot:
            reply = probe.receive(probe.send("INVENTORY_INPUT", 2, *merc, slot, revision),
                                  ("inventory_input", "error"), deadline, guard)
            if not reply.get("queued"):
                raise SmokeFailure(f"the click on the money was not queued: {reply}")
            wait_inventory_ui(probe, guard, lambda ui: ui["open"] and ui["source"] == slot, timeout, "the money held")
        reply = probe.receive(probe.send("MONEY_INPUT", *merc, slot, revision), ("money_input", "error"), deadline, guard)
        if reply.get("kind") != "money_input" or not reply.get("queued"):
            raise SmokeFailure(f"the click on the money button was not queued: {reply}")
        box = wait_ui(probe, guard, deadline, lambda value: value["box"]["shown"], "stock's question about the money")["box"]
        if box["text"] != QUESTION % f"${amount}" or box["button_count"] != 2:
            raise SmokeFailure(f"the money button does not ask stock's question: {box}")
        x, y, width, height = box["button" if answer == "YES" else "button_no"]
        time.sleep(0.3)
        click(probe, guard, deadline, x + width // 2, y + height // 2, "LEFT")
        wait_ui(probe, guard, deadline, lambda value: not value["box"]["shown"], "the question closed")
        asked.append({"text": box["text"], "answer": answer})
        if answer == "NO":
            time.sleep(2)
            states = _states(probes, deadline, guard)
            now = purse(inventory_of(states[owner], merc)), balances(probes, deadline, guard)
            if now != ([(slot, amount)], start):
                raise SmokeFailure(f"NO changed something: {now}, {start} in the account before")
    wait_purse(probes, guard, deadline, owner, seed, 0)
    until, now = min(deadline, time.monotonic() + 30), None
    while time.monotonic() < until:
        now = balances(probes, deadline, guard)
        if now == [start[0] + amount] * 2:
            evidence["paid_in"] = {"asked": asked, "before": start, "after": now}
            return now[0]
        time.sleep(0.2)
    raise SmokeFailure(f"the account holds {now} after {amount} on top of {start}")


def money_box(probe, guard, deadline, predicate, what):
    return wait_ui(probe, guard, deadline, lambda value: predicate(value["money_box"]), what)["money_box"]


def count_out(probe, guard, deadline, box, presses):
    """Clicks the box's buttons: (button, mouse button) with $1000, $100 and $10 as 0, 1 and 2."""
    total, removing = box["remaining"] + box["removing"], box["removing"]
    for button, mouse in presses:
        removing += (1000, 100, 10)[button] * (1 if mouse == "LEFT" else -1)
        click(probe, guard, deadline, *box["buttons"][button], mouse)
        box = money_box(probe, guard, deadline, lambda now: now["shown"] and now["removing"] == removing,
                        f"{removing} counted out")
        if box["remaining"] != total - removing:
            raise SmokeFailure(f"the box does not count the rest: {box}")
        time.sleep(0.3)
    return box


def take_out(probes, guard, timeout, owner, seed, evidence):
    """Takes money out of the account with stock's box, then splits it."""
    deadline = time.monotonic() + timeout
    probe, merc = probes[owner], tuple(seed["actor"])
    start = balances(probes, deadline, guard)
    if start[0] != start[1] or start[0] < 2000:
        raise SmokeFailure(f"the account cannot pay for this check: {start}")

    def open_box(operation, source):
        ui = wait_inventory_ui(probe, guard, lambda ui: ui["open"] and ui["outstanding"] == 0 and ui["source"] == 0xFFFF and
                               tuple(ui["actor"]) == merc, timeout, "the merc's panel with nothing held")
        reply = probe.receive(probe.send(operation, *merc, source, ui["inventory_revision"]),
                              ("money_input", "split_input", "error"), deadline, guard)
        if reply.get("kind") == "error" or not reply.get("queued"):
            raise SmokeFailure(f"{operation} was not queued: {reply}")
        return money_box(probe, guard, deadline, lambda now: now["shown"], "stock's money box")

    # 1. A right-click beside the buttons takes nothing.
    box = open_box("MONEY_INPUT", 0xFFFF)
    if box["source"] != 0xFFFF or (box["remaining"], box["removing"]) != (start[0], 0):
        raise SmokeFailure(f"the box does not show the account's {start[0]}: {box}")
    count_out(probe, guard, deadline, box, [(0, "LEFT")])
    time.sleep(1)
    painted = money_box(probe, guard, deadline, lambda now: now["shown"], "the money box")["pixels"]
    click(probe, guard, deadline, box["corner"][0] + 250, box["corner"][1] + 100, "RIGHT")
    money_box(probe, guard, deadline, lambda now: not now["shown"], "the money box closed")
    time.sleep(2)
    bare = money_box(probe, guard, deadline, lambda now: not now["shown"], "the money box closed")["pixels"]
    if painted == bare:
        raise SmokeFailure("the players cannot see the money box: its place on the screen looks the same with and without it")
    now = purse(inventory_of(_states(probes, deadline, guard)[owner], merc)), balances(probes, deadline, guard)
    if now != ([], start):
        raise SmokeFailure(f"closing the box moved money: {now}, {start} in the account before")

    # 2. Stock pays out at most 20000 at once, and says so.
    if start[0] >= 21000:
        box = open_box("MONEY_INPUT", 0xFFFF)
        box = count_out(probe, guard, deadline, box, [(0, "LEFT")] * 20)
        click(probe, guard, deadline, *box["buttons"][0], "LEFT")
        warning = wait_ui(probe, guard, deadline, lambda value: value["box"]["shown"], "stock's limit")["box"]
        if warning["button_count"] != 1 or "20,000" not in warning["text"]:
            raise SmokeFailure(f"more than 20000 at once does not bring stock's message: {warning}")
        x, y, width, height = warning["button"]
        time.sleep(0.3)
        click(probe, guard, deadline, x + width // 2, y + height // 2, "LEFT")
        money_box(probe, guard, deadline, lambda now: now["shown"] and now["removing"] == 20000, "the box after the message")
        time.sleep(0.5)
        click(probe, guard, deadline, box["corner"][0] + 250, box["corner"][1] + 100, "RIGHT")
        money_box(probe, guard, deadline, lambda now: not now["shown"], "the money box closed again")
        evidence["limit"] = warning["text"]

    # 3. $1000 + 2 x $100 - $100 + 3 x $10, and Done.
    box = open_box("MONEY_INPUT", 0xFFFF)
    box = count_out(probe, guard, deadline, box, [(0, "LEFT"), (1, "LEFT"), (1, "LEFT"), (1, "RIGHT")] + [(2, "LEFT")] * 3)
    probe.receive(probe.send("SCREENSHOT"), ("screenshot", "error"), deadline, guard)
    time.sleep(1)
    click(probe, guard, deadline, *box["buttons"][3], "LEFT")
    states, found = wait_purse(probes, guard, deadline, owner, seed, 1130)
    until, now = min(deadline, time.monotonic() + 30), None
    while now != [start[0] - 1130] * 2:
        if time.monotonic() > until:
            raise SmokeFailure(f"the account holds {now} after 1130 out of {start}")
        time.sleep(0.2)
        now = balances(probes, deadline, guard)
    slot = found[0][0]
    ui = wait_inventory_ui(probe, guard, lambda ui: ui["open"] and ui["source"] == slot, timeout, "the money on the cursor")
    evidence["taken_out"] = {"before": start, "after": now, "slot": slot}

    # 4. Put it down, and split 200 off with the other mouse button.
    reply = probe.receive(probe.send("INVENTORY_INPUT", 2, *merc, slot, ui["inventory_revision"]),
                          ("inventory_input", "error"), deadline, guard)
    if not reply.get("queued"):
        raise SmokeFailure(f"the click that puts the money down was not queued: {reply}")
    box = open_box("SPLIT_INPUT", slot)
    if (box["source"], box["remaining"]) != (slot, 1130):
        raise SmokeFailure(f"the box does not show the money in slot {slot}: {box}")
    box = count_out(probe, guard, deadline, box, [(1, "LEFT")] * 2)
    probe.receive(probe.send("SCREENSHOT"), ("screenshot", "error"), deadline, guard)
    time.sleep(1)
    click(probe, guard, deadline, *box["buttons"][3], "LEFT")
    until, piles = min(deadline, time.monotonic() + 30), None
    while piles is None or sorted(entry[1] for entry in piles) != [200, 930] or dict(piles).get(slot) != 930:
        if time.monotonic() > until:
            raise SmokeFailure(f"splitting 200 off 1130 left {piles}")
        time.sleep(0.1)
        piles = purse(inventory_of(_states(probes, deadline, guard)[owner], merc))
    part = next(entry[0] for entry in piles if entry[1] == 200)
    wait_inventory_ui(probe, guard, lambda ui: ui["open"] and ui["source"] == part, timeout, "the part on the cursor")
    time.sleep(1)
    if money_box(probe, guard, deadline, lambda now: not now["shown"], "the money box closed")["pixels"] in (painted, box["pixels"]):
        raise SmokeFailure("the money box is gone and still on the screen")
    if balances(probes, deadline, guard) != now:
        raise SmokeFailure("splitting money the merc carries changed the account")
    evidence["split"] = piles
    return now[0]


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the containers probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-containers-"))
    print(f"Installed containers logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": f"loot_on_furniture_{args.mode}", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_LOOT=args.mode))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients)
        probes = [_Probe(client) for client in clients]
        seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
        deadline = time.monotonic() + timeout
        while not _secured_marker_sectors(server):
            if time.monotonic() > deadline:
                raise SmokeFailure("the seeded A9 victory never secured the sector")
            guard()
            time.sleep(0.2)
        wait_for_marker(server, "[co-op entry test] furniture loot seeded", timeout)
        seed = parse_seed(log_text(server))
        if not seed or seed["mode"] != args.mode:
            raise SmokeFailure("the furniture loot seed line is malformed")
        evidence["seed"] = seed
        deadline = time.monotonic() + timeout
        states = _states(probes, deadline, guard)
        columns = states[0]["columns"]
        if args.mode in ("closed", "locked"):
            owner = owner_of(states, seed["actor"])
            evidence["owner"] = owner
            done = closed_crate(probes, guard, timeout, owner, seed, evidence, server)
            for client in clients:
                supervisor.stop(client, expected_exit=0, timeout_seconds=30)
            evidence["passed"] = True
            print(f"PASS: {done}.", flush=True)
            return 0
        if seed["height"] <= 0 or sorted(steps(columns, seed["action"], seed["tile"])) != [0, 1]:
            raise SmokeFailure(f"the seeded loot does not lie on furniture a merc stands beside: {seed}")
        owner = owner_of(states, seed["actor"])
        probe = probes[owner]
        evidence["owner"] = owner

        # The merc sees loot within twelve tiles: go near it first, on foot.
        merc = _actor(states[owner], seed["actor"])
        if max(steps(columns, merc["grid"], seed["tile"])) > MARKER_RADIUS:
            near = [tile for tile in near_door_tiles(states[owner], merc["grid"], seed["action"])
                    if max(steps(columns, tile, seed["tile"])) > 1]
            evidence["walked_near"] = walk_onto(probes, guard, owner, merc, near, timeout,
                                                "no tile near the furniture could be reached")
            states = _states(probes, deadline, guard)
        start = _actor(states[owner], seed["actor"])["grid"]
        select_and_look(probe, guard, deadline, seed)

        # 1. The marker, the tile under it, and the hand.
        before = carried(inventory_of(states[owner], seed["actor"]), seed["items"])
        sent = private_marker(inventory_of(states[owner], seed["actor"]), seed["tile"])
        if not sent or not 1 <= sent["height"] <= 4 or sent["container"] != (args.mode == "open"):
            raise SmokeFailure(f"the server's marker does not say what the loot lies on: {sent}")
        marker = wait_marker(probe, guard, deadline, seed["tile"], lambda entry: not entry["in_reach"],
                             "the client draws no marker on the furniture")
        # On low furniture the marker can lie over that tile; only the clicks on furniture itself must rule it out.
        if marker["floor"] == seed["tile"] and args.mode in ("table", "open"):
            raise SmokeFailure(f"the marker lies over its own ground tile, so a click there proves nothing: {marker}")
        evidence["marker"] = {**marker, "height": sent["height"], "container": sent["container"]}
        evidence["hand_after"] = [hand_at(probe, guard, deadline, (marker["x"], marker["y"]))]

        if args.mode == "money":
            had = sum(entry[1] for entry in purse(inventory_of(states[owner], seed["actor"])))
            click(probe, guard, deadline, marker["x"], marker["y"], "LEFT")
            choose_first(probe, guard, deadline, len(AMOUNTS))
            until, now = min(deadline, time.monotonic() + 60), None
            while now not in [[had + amount] for amount in AMOUNTS] or states[owner]["outstanding"]:
                if time.monotonic() > until:
                    raise SmokeFailure(f"the first click took no money: {now}, receipt {states[owner].get('receipt')}")
                time.sleep(0.1)
                states = _states(probes, deadline, guard)
                now = [entry[1] for entry in purse(inventory_of(states[owner], seed["actor"]))]
            marker = wait_marker(probe, guard, deadline, seed["tile"], lambda entry: entry["in_reach"],
                                 "the rest of the money is not in reach of the merc beside it")
            click(probe, guard, deadline, marker["x"], marker["y"], "LEFT")
            states, found = wait_purse(probes, guard, deadline, owner, seed, had + sum(AMOUNTS))
            evidence["purse"] = {"before": had, "first": now, "second": found}
            balance = pay_in(probes, guard, timeout, owner, seed, *found[0], evidence)
            left = take_out(probes, guard, timeout, owner, seed, evidence)
            for client in clients:
                supervisor.stop(client, expected_exit=0, timeout_seconds=30)
            evidence["passed"] = True
            print(f"PASS: two clicks took {AMOUNTS[0]} and {AMOUNTS[1]} dollars from a table on tile {seed['tile']} into one "
                  f"pocket; stock's money button asked, NO changed nothing and YES brought the shared account from "
                  f"{evidence['paid_in']['before'][0]} to {balance} for both players. Stock's money box paid 1130 of it out "
                  f"again, down to {left}, and split 200 off that; a right-click beside the buttons took nothing"
                  f"{', and 20000 is the most at once' if 'limit' in evidence else ''}.", flush=True)
            return 0

        # 2. One click: the walk and the first item.
        click(probe, guard, deadline, marker["x"], marker["y"], "LEFT")
        choose_first(probe, guard, deadline, len(seed["items"]))
        states, now = wait_taken(probes, guard, deadline, owner, seed, before, 1)
        merc = _actor(states[owner], seed["actor"])
        if merc["grid"] == start or steps(columns, merc["grid"], seed["tile"]) not in ((0, 1), (1, 0)):
            raise SmokeFailure(f"the merc took the first item from tile {merc['grid']}, not from beside {seed['tile']}")
        beside = merc["grid"]
        evidence["first"] = {"from": start, "beside": beside, "carried": now}

        if args.mode == "owned":
            evidence["owner_reacted"] = owner_reaction(probes, guard, server, deadline)
            for client in clients:
                supervisor.stop(client, expected_exit=0, timeout_seconds=30)
            evidence["passed"] = True
            print(f"PASS: one click took a thing that belongs to somebody from a table on tile {seed['tile']}; "
                  f"{evidence['owner_reacted']['line']}, and the game went on for both players.", flush=True)
            return 0

        # 3. The picture of the furniture, off the marker: the second item, no step.
        marker = wait_marker(probe, guard, deadline, seed["tile"], lambda entry: entry["in_reach"],
                             "the rest of the loot is not in reach of the merc beside it")
        boxes = people_boxes(probe, guard, deadline, states[owner])
        points = clear_points(marker["picture"], boxes)
        evidence["picture"] = {"points": marker["picture"], "people": boxes, "clear": points}
        if not points:
            raise SmokeFailure(f"no point on the furniture's picture is clear of people: {evidence['picture']}")
        point = points[len(points) // 2]
        evidence["hand_after"].append(hand_at(probe, guard, deadline, point))
        click(probe, guard, deadline, *point, "LEFT")
        states, now = wait_taken(probes, guard, deadline, owner, seed, before, 2)
        if [after - old for after, old in zip(now, before)] != [1, 1]:
            raise SmokeFailure(f"the merc carries {now} of {seed['items']}, {before} before: not one more of each")
        if any(_actor(state, seed["actor"])["grid"] != beside for state in states):
            raise SmokeFailure("the merc took a step for the second item")
        left = [inventory["actor"] for state in states for inventory in state["inventories"]
                if private_marker(inventory, seed["tile"])]
        if left and args.mode == "table":
            raise SmokeFailure(f"mercs {left} still see loot on the empty table")
        evidence["second"] = {"carried": now, "still_marked": left}
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: two clicks took both items {'out of an open cupboard' if args.mode == 'open' else 'from a table'} "
              f"on tile {seed['tile']} ({seed['height']} pixels high); the merc walked from {start} to {beside} for the "
              f"first and took no step for the second.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed containers failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "containers-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
