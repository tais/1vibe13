#!/usr/bin/env python3
"""Installed fire preview: the hit chance and AP cost of a shot before it is fired.

Two clients join the untouched starter battle and wait for the players' turn.
On client A the camera is put on a seen enemy. With the mouse on its body the
move cursor turns into the selected merc's gun cursor by itself and locks
onto the enemy at the highest aim the merc can pay, as stock's does in
turn-based combat with its option "start at maximum aim" (a throwing knife
starts unaimed); off the enemy the walk cursor comes back. The server answers a preview for
exactly the locked shot and the target cursor carries stock's decoration
(slice 8): the shot's cost centred on it and one chance bar for the
server's chance, smoothed as stock's (it settles on the chance, or one
below after a rise), with stock's geometry and fill on the 35 x 35 cursor.
Off the enemy no bar shows. At the highest aim one right-click shows stock's
yellow ring and the next starts over without aim; from there a right-click adds
an aim level and the numbers follow. A left-click fires at that aim: the shot is applied and the
merc spends exactly the previewed points on both clients. A set mouse
position, queued mouse input and what the client reports drawing on its
cursor, not painted pixels.

The starter battle's enemies stand beyond the guns' range, so the untouched
run's chance is 0. With --close-shot the test host first puts the selected
merc three to five tiles from an enemy it then sees (a seeded placement);
the run then requires a chance above 0 and a bar with pixels in it.

--weapon does the same with another weapon stock aims like a gun, which the host
puts in the merc's hand first: `knife` three throwing knives, `rocket` a rocket
launcher of one shot and `loaded` one with a rocket in it, both six to nine tiles
away. After the shot one knife is gone, the first launcher lies empty at the
merc's feet and the second is empty in the hand; then the merc's turn goes on.
With --tank the enemy is a tank of the queen's, put there first.
"""
import argparse
import json
from pathlib import Path
import re
import time

from full_engine_coop_installed_battle_resume import prepare_run, start_new_battle, wait_for_player_turn
from full_engine_coop_installed_cursor import TARGET, WALK, click, cursor_reply, mouse_at, wait_cursor, wheel
from full_engine_coop_installed_move_preview import MOVE_NUMBER_POINT, flash_color, shown_number
from full_engine_coop_installed_hover import actor_screen, centre, hover
from full_engine_coop_installed_inventory import HAND, _inventories
from full_engine_coop_installed_movement import _actor, _states
from full_engine_coop_installed_process_smoke import (
    ProcessSupervisor, SmokeFailure, log_text, process_environment, wait_for_marker,
)

ROOT = Path(__file__).resolve().parents[1]
APPLIED, TERMINAL_REFUSALS = 3, (2, 4, 5)
# Stock's target cursor in this install: 35 x 35 with the hotspot in its middle, larger with more aim; its
# one bar (DrawChanceToHitBars) begins 17 pixels up and left of the hotspot, with 33 pixels inside.
SMALLEST_TARGET, BAR_BEFORE, BAR_INTERIOR = 35, 17, 33
PLACED = re.compile(r"\[co-op entry test\] shot placed: actor=(\d+):(\d+); target=(\d+):(\d+); grid=(-?\d+); "
                    r"target-grid=(-?\d+); distance=(\d+); cost=(-?\d+); ap=(-?\d+)")
GIVEN = re.compile(r"\[co-op entry test\] weapon given: actor=(\d+):(\d+); kind=(\w+); item=(\d+); count=(\d+); "
                   r"discarded=(\d+)")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--close-shot", action="store_true",
                        help="put the selected merc three to five tiles from a seen enemy first (seeded)")
    parser.add_argument("--weapon", choices=("knife", "rocket", "loaded"),
                        help="a close shot with this weapon instead of the gun (seeded)")
    parser.add_argument("--tank", action="store_true", help="the enemy is a tank (seeded; with --weapon)")
    args = parser.parse_args(argv)
    if args.tank and not args.weapon:
        parser.error("--tank needs --weapon")
    args.close_shot = args.close_shot or args.weapon is not None
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def aim_preview(probe, guard, deadline):
    reply = probe.receive(probe.send("AIM_PREVIEW"), ("aim_preview", "error"), deadline, guard)
    if reply.get("kind") != "aim_preview":
        raise SmokeFailure(f"the client did not report its aim: {reply}")
    return reply


def shown_bar(reply):
    """The cursor's chance bar from a CURSOR reply when the client composed it
    and drew it on the cursor, else None."""
    bar = ((reply or {}).get("decoration") or {}).get("bar") or {}
    return bar if bar.get("shown") and bar.get("drawn") else None


def bar_settled(value, chance):
    """Stock's smoothing, gbCtH = (gbCtH + chance) / 2, settles on the chance,
    or one below it after a rise."""
    return value in (chance, chance - 1)


def bar_fill(value):
    """Stock's fill for the 33 pixels inside the bar (ChanceBarFillPixels)."""
    return BAR_INTERIOR * min(value, 99) // 99


def check_target_decoration(cursor, preview):
    """The target cursor shows the shot as stock's does: the cost centred, the
    chance in one bar with stock's geometry and fill."""
    number, bar = shown_number(cursor), shown_bar(cursor)
    box = (cursor.get("decoration") or {}).get("box")
    if cursor.get("cursor") != TARGET or number is None or bar is None:
        raise SmokeFailure(f"the target cursor does not carry the shot's number and bar: {cursor}")
    if (number["value"] != preview["ap"] or not number["centred"] or
            number["invalid"] != (preview["ap"] > preview["available"]) or
            number["color"] != flash_color(number["flash_ms"])):
        raise SmokeFailure(f"the target cursor's number is not the shot's cost {preview}, centred: {number}")
    if bar["chance"] != preview["chance"] or not bar["option"]:
        raise SmokeFailure(f"the bar does not show the server's chance {preview['chance']}: {bar}")
    side = box[2] if box else 0
    begins = side // 2 - BAR_BEFORE
    if (side < SMALLEST_TARGET or box != [side // 2, side // 2, side, side] or
            (bar["left"], bar["top"], bar["interior"]) != (begins, begins, BAR_INTERIOR) or
            bar["fill"] != bar_fill(bar["value"])):
        raise SmokeFailure(f"the bar is not stock's on this cursor: box {box}, bar {bar}")
    return number, bar


def wait_answered(probe, guard, deadline, aim=None, within=20, settle=1.0):
    """Polls until the Screen aims at an actor (at `aim`, when given), holds
    the server's answer for exactly that shot and its cursor carries it; then
    waits up to `settle` seconds for the bar to settle. Returns the last aim
    reply, with the cursor reply under "cursor"."""
    until = min(deadline, time.monotonic() + within)
    reply, cursor = {}, {}
    while time.monotonic() < until:
        reply = aim_preview(probe, guard, deadline)
        if reply.get("aiming") and (aim is None or reply["aim"] == aim) and reply["preview"]["ready"]:
            cursor = cursor_reply(probe, guard, deadline)
            number, bar = shown_number(cursor), shown_bar(cursor)
            if (cursor.get("cursor") == TARGET and number and bar and number["value"] == reply["preview"]["ap"] and
                    bar["chance"] == reply["preview"]["chance"]):
                break
        time.sleep(0.1)
    else:
        raise SmokeFailure(f"the target cursor never showed the server's numbers for the shot: {reply}, "
                           f"cursor {cursor}")
    settled = min(deadline, time.monotonic() + settle)
    while True:
        check_target_decoration(cursor, reply["preview"])
        bar = shown_bar(cursor)
        if bar_settled(bar["value"], bar["chance"]):
            return dict(reply, cursor=cursor)
        if time.monotonic() >= settled:
            raise SmokeFailure(f"the bar never settled on the chance {bar['chance']} within {settle} s: {bar}")
        time.sleep(0.05)
        cursor = cursor_reply(probe, guard, deadline)


def start_over(probe, guard, deadline, point, thrown):
    """The aim a new shot started with, and the same shot without aim: at the highest aim the merc can pay
    (always, but for a thrown knife) one right-click shows the yellow ring and a second one starts over."""
    started = wait_answered(probe, guard, deadline)
    if thrown or not started["preview"]["max_aim"]:
        if started["aim"]:
            raise SmokeFailure(f"this shot has no aim to start with: {started}")
        return started, started
    if not started["aim"] or started["preview"]["ap"] > started["preview"]["available"]:
        raise SmokeFailure(f"the shot does not start at the highest aim the merc can pay: {started}")
    time.sleep(0.5)     # what one aim more would cost comes a moment after the price
    click(probe, guard, deadline, *point, "RIGHT")
    click(probe, guard, deadline, *point, "RIGHT")
    return started, wait_answered(probe, guard, deadline, aim=0)


def check_walk_off_target(probe, guard, deadline):
    """Off the enemy: the walk cursor without a bar; a number, when the move is
    priced, stands in the walk cursor's own place."""
    cursor = cursor_reply(probe, guard, deadline)
    number = shown_number(cursor)
    if cursor.get("cursor") != WALK or (cursor.get("decoration") or {}).get("bar", {}).get("shown"):
        raise SmokeFailure(f"off the enemy the cursor is not the walk cursor without a bar: {cursor}")
    if number is not None and (number["centred"] or number["point"] != MOVE_NUMBER_POINT):
        raise SmokeFailure(f"off the enemy the walk cursor's number is not at {MOVE_NUMBER_POINT}: {number}")
    return cursor


def placement(log, merc):
    """The host's shot placement for `merc`, or None."""
    for match in PLACED.finditer(log):
        values = [int(value) for value in match.groups()]
        if tuple(values[0:2]) == tuple(merc):
            return {"target": values[2:4], "grid": values[4], "target_grid": values[5], "distance": values[6],
                    "cost": values[7], "ap": values[8]}
    return None


def place_shot(server, run, merc, words, timeout):
    """Has the host put `merc` near an enemy for a shot; returns its placement."""
    trigger = run / "server" / "shot-trigger.request"
    trigger.write_text(" ".join(map(str, (*merc, *words))) + "\n", encoding="ascii")
    trigger.rename(run / "server" / "shot-trigger.txt")
    wait_for_marker(server, "[co-op entry test] shot pla", timeout)
    placed = placement(log_text(server), merc)
    if not placed:
        raise SmokeFailure(f"the host could not put merc {merc} near an enemy for the shot")
    return placed


def wait_spent(weapon, probes, owner, shooter, deadline, guard, within=20):
    """Waits until the owner's inventory shows the shot; returns the hand and the ground."""
    until = min(deadline, time.monotonic() + within)
    while True:
        shown = _inventories(_states(probes, deadline, guard))[owner][shooter]
        after = {"hand": shown["slots"][HAND], "ground": shown["ground"]}
        if weapon and weapon_spent(weapon, shown):
            return after
        if time.monotonic() >= until:
            raise SmokeFailure(f"the weapon is not as stock leaves it after the shot: {weapon}, {after}")
        time.sleep(0.2)


def given_weapon(log, merc):
    """The weapon the host put in `merc`'s hand, or None."""
    for match in GIVEN.finditer(log):
        if (int(match.group(1)), int(match.group(2))) == tuple(merc):
            return {"kind": match.group(3), "item": int(match.group(4)), "count": int(match.group(5)),
                    "discarded": int(match.group(6))}
    return None


def weapon_spent(weapon, inventory):
    """Whether the owner's inventory shows the weapon as stock leaves it after one shot."""
    hand = inventory["slots"][HAND]
    held = (hand["item"], hand["count"])
    if weapon["kind"] == "knife":
        return held == (weapon["item"], weapon["count"] - 1)
    if weapon["kind"] in ("loaded", "attached"):
        return held == (weapon["item"], 1)
    on_the_ground = [item["summary"]["item"] for item in inventory["ground"]["items"]]
    return held == (0, 0) and weapon["discarded"] in on_the_ground


def drawn_at(state, identity):
    """The grid an actor is drawn on in a client state, or None while it is
    not drawn."""
    return next((actor["grid"] for actor in state.get("actors", [])
                 if (actor["slot"], actor["inc"]) == tuple(identity) and actor.get("pose")), None)


def enemy_on_screen(probe, guard, deadline, state, within=20, target=None):
    """Puts the camera on a seen enemy (`target` when given) and returns a
    screen point on its body inside the map view (test plumbing; a player
    scrolls there)."""
    layout = cursor_reply(probe, guard, deadline)
    width, bottom = layout["screen"][0], layout["viewport_bottom"]
    enemies = [actor for actor in state["actors"]
               if actor.get("hostile") and actor.get("pose") and actor["life"] > 0 and
               (target is None or (actor["slot"], actor["inc"]) == tuple(target))]
    if not enemies:
        raise SmokeFailure(f"the battle shows no enemy to aim at (wanted {target})")
    enemy = enemies[0]
    reply = probe.receive(probe.send("CENTER", enemy["grid"]), ("center", "error"), deadline, guard)
    if reply.get("kind") != "center" or not reply.get("centred"):
        raise SmokeFailure(f"the camera could not be put on the enemy: {reply}")
    until = min(deadline, time.monotonic() + within)
    while time.monotonic() < until:
        drawn = actor_screen(probe, guard, deadline, (enemy["slot"], enemy["inc"]))
        if drawn:
            point = centre(drawn["box"])
            if 0 <= point[0] < width and 0 <= point[1] < bottom:
                return point
        time.sleep(0.2)
    raise SmokeFailure(f"enemy {enemy['slot']}:{enemy['inc']} never showed on the map view")


def empty_point(probe, guard, deadline, enemy, within=4):
    """Moves the mouse to a point on the map view, away from `enemy`, where no
    actor is drawn, and returns it."""
    layout = cursor_reply(probe, guard, deadline)
    width, bottom = layout["screen"][0], layout["viewport_bottom"]
    offsets = ((0, 220), (-320, 160), (320, 160), (-320, -60), (320, -60), (0, 400))
    for dx, dy in offsets:
        x = min(max(enemy[0] + dx, 8), width - 8)
        y = min(max(enemy[1] + dy, 8), bottom - 8)
        if abs(x - enemy[0]) < 120 and abs(y - enemy[1]) < 120:
            continue
        mouse_at(probe, guard, deadline, x, y)
        until, empty = min(deadline, time.monotonic() + within), 0
        while time.monotonic() < until:
            # A world update can blank the drawn label for a frame: an empty
            # point reads empty several times in a row.
            reply = hover(probe, guard, deadline)
            empty = empty + 1 if reply.get("ready") and not reply.get("actor") else 0
            if empty >= 5:
                return (x, y)
            time.sleep(0.1)
    raise SmokeFailure(f"no empty point on the map view away from the enemy at {enemy}")


def settled_points(probes, guard, deadline, shooter, before, settle=3.0, within=60):
    """The shooter's points once both clients agree on a value below `before`
    that has held for `settle` seconds (stock deducts a shot's points once, as
    it fires), or None."""
    until = min(deadline, time.monotonic() + within)
    last, since = None, None
    while time.monotonic() < until:
        points = {_actor(state, shooter)["ap"] for state in _states(probes, deadline, guard)}
        if len(points) == 1:
            value = points.pop()
            if value != last:
                last, since = value, time.monotonic()
            elif value < before and time.monotonic() - since >= settle:
                return value
        time.sleep(0.2)
    return None


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("fire-preview probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    run = prepare_run(installed, "ja2-coop-fire-preview-", ("server", "client-a", "client-b"))
    print(f"Installed fire-preview logs: {run}", flush=True)
    evidence = {"qualification_scope": "seeded_close_shot_chance_bar" if args.close_shot else
                "starter_battle_aimed_shot_preview", "seeded_native_fixture": args.close_shot,
                "physical_input_verified": False, "queued_key_input": True, "paint_verified": False,
                "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        server, clients, states = start_new_battle(supervisor, fixture, client_exe, run, environment, timeout)
        probes, guard, states = wait_for_player_turn(clients, server, timeout)
        deadline = time.monotonic() + timeout
        owner = probes[0]
        target = None
        if args.close_shot:
            merc = tuple(cursor_reply(owner, guard, deadline)["selected"])
            words = [*([args.weapon] if args.weapon else []), *(["tank"] if args.tank else [])]
            placed = evidence["placement"] = place_shot(server, run, merc, words, timeout)
            target = tuple(placed["target"])
            # Both clients show the merc on its new tile and the enemy it sees.
            while time.monotonic() < deadline:
                states = _states(probes, deadline, guard)
                if all(drawn_at(state, merc) == placed["grid"] and drawn_at(state, target) is not None
                       for state in states):
                    break
                time.sleep(0.2)
            else:
                raise SmokeFailure(f"the clients never showed merc {merc} on grid {placed['grid']} seeing {target}")
        point = enemy_on_screen(owner, guard, deadline, _states(probes, deadline, guard)[0], target=target)
        evidence["mouse"] = list(point)
        # Stock's mouse over a seen enemy: the gun's cursor, locked, no click.
        mouse_at(owner, guard, deadline, *point)
        wait_cursor(owner, guard, deadline, TARGET)
        wait_answered(owner, guard, deadline)
        # Off the enemy the walk cursor comes back; back on it, it locks again.
        away = empty_point(owner, guard, deadline, point)
        evidence["away"] = list(away)
        wait_cursor(owner, guard, deadline, WALK)
        evidence["away_cursor"] = check_walk_off_target(owner, guard, deadline)
        mouse_at(owner, guard, deadline, *point)
        wait_cursor(owner, guard, deadline, TARGET)
        evidence["started"], first = start_over(owner, guard, deadline, point, args.weapon == "knife")
        evidence["first"] = first
        if args.close_shot and (first["preview"]["chance"] <= 0 or shown_bar(first["cursor"])["fill"] <= 0):
            raise SmokeFailure(f"the close shot's chance or bar is empty: {first['preview']}, "
                               f"{shown_bar(first['cursor'])}")
        answered = first
        if first["preview"]["max_aim"] >= 1:
            # Stock's right-click on a locked target adds an aim level; the
            # preview follows it (more aim never costs fewer points or lowers
            # the chance).
            click(owner, guard, deadline, *point, "RIGHT")
            answered = wait_answered(owner, guard, deadline, aim=1)
            evidence["second"] = answered
            if (answered["preview"]["ap"] < first["preview"]["ap"] or
                    answered["preview"]["chance"] < first["preview"]["chance"]):
                raise SmokeFailure(f"more aim cost fewer points or lowered the chance: {first} -> {answered}")
            # Stock's wheel on the locked shot: up takes an aim level, down adds one.
            wheel(owner, guard, deadline, *point, "UP")
            evidence["wheel_up"] = wait_answered(owner, guard, deadline, aim=0)
            wheel(owner, guard, deadline, *point, "DOWN")
            answered = wait_answered(owner, guard, deadline, aim=1)
        shooter, target = tuple(answered["shooter"]), tuple(answered["target"])
        preview = answered["preview"]
        chance, cost, available = preview["chance"], preview["ap"], preview["available"]
        check_target_decoration(answered["cursor"], preview)
        if not preview["possible"] or cost <= 0 or not 0 <= chance <= 100:
            raise SmokeFailure(f"the server did not offer a shot to fire: {preview}")
        state = _states(probes, deadline, guard)
        before = _actor(state[0], shooter)["ap"]
        if available != before:
            raise SmokeFailure(f"the preview counts {available} points, the merc has {before}")
        previous = (state[0].get("receipt") or {}).get("command", 0)
        life = evidence["target_life"] = [_actor(state[0], target)["life"]]
        click(owner, guard, deadline, *point, "LEFT")
        receipt = None
        while time.monotonic() < deadline and receipt is None:
            current = _states(probes, deadline, guard)[0].get("receipt") or {}
            if current.get("command", 0) > previous and current.get("status") in (APPLIED, *TERMINAL_REFUSALS):
                receipt = current
            else:
                time.sleep(0.1)
        evidence["receipt"] = receipt
        if not receipt or receipt.get("status") != APPLIED:
            raise SmokeFailure(f"the left-click did not fire the previewed shot: {receipt}")
        after = settled_points(probes, guard, deadline, shooter, before)
        evidence["points"] = {"before": before, "previewed_cost": cost, "after": after}
        if after is None:
            raise SmokeFailure(f"the merc's points never settled below {before} on both clients after the shot")
        if after != before - cost:
            raise SmokeFailure(f"the shot cost {before - after} points, the preview said {cost}")
        if args.weapon:
            weapon = evidence["weapon"] = given_weapon(log_text(server), shooter)
            evidence["afterwards"] = wait_spent(weapon, probes, 0, shooter, deadline, guard)
        life.extend(actor["life"] for actor in _states(probes, deadline, guard)[0]["actors"]
                    if (actor["slot"], actor["inc"]) == target)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        aims = f"it started at aim {evidence['started']['aim']}; aim {first['aim']}: hit {first['preview']['chance']}%, {first['preview']['ap']} AP"
        if "second" in evidence:
            aims += f"; aim {answered['aim']}: hit {chance}%, {cost} AP"
        bar = shown_bar(answered["cursor"])
        print(f"PASS: client A aimed merc {shooter[0]}:{shooter[1]} at {target[0]}:{target[1]} and held the "
              f"server's preview ({aims}, of {available}); the target cursor carried the cost {cost} "
              f"centred and a chance bar settled at {bar['value']} for {bar['chance']}% ({bar['fill']} of "
              f"{bar['interior']} pixels), none off the enemy; a left-click fired at aim {answered['aim']} and "
              f"both clients show {before} -> {after} points. The {'tank' if args.tank else 'enemy'}'s health: "
              f"{' -> '.join(map(str, life))}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed fire preview failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "fire-preview-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
