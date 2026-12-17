#!/usr/bin/env python3
"""Installed refusal of a bayonet attack sent as gunfire.

Two clients join the untouched starter battle. On the player's turn the test
host puts a loaded gun from the game data, with a blade from the game data
fitted as its bayonet, in every player merc's hand, set to the bayonet mode
through the stock mode change, and puts the first merc two tiles from the
nearest enemy with the tile between them free.

In the bayonet mode stock's FireWeapon turns a shot into a blade attack, and
UseBlade strikes whoever stands on the target tile without checking the
distance. The attack's price is the blade's: the walk to a tile next to the
enemy and the stab (CalcTotalAPsToAttack). Two tiles away that walk is
affordable, so before the fix co-op's aimed fire took the command and the
merc stabbed from where it stood. Now co-op's aimed fire and its fire at a
tile refuse the mode.

The merc's owner sends both at that enemy through the shipping controller
(the same path as the fire probes): both must come back refused by the game
(GameplayRejected), with nothing spent and the enemy untouched on both
clients. Then the owner cycles the gun to the next mode through the stock
mode change (single), and the same aimed shot at the same enemy must be
applied and spend ammunition on both clients: the refusal was the bayonet's,
not the enemy's or the turn's.

Each refusal also reaches the player once (slice 8, part 5): the sender's
message lane gains one line in stock's feedback colour and priority, "Command
rejected: gameplay rejected", stock's UI message shows it centred, no second
line follows for the same command, and the other client shows none. The
applied control shot adds no such line.

Seeded weapons and placement; controller input, not physical OS input or
painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_cursor import cursor_reply
from full_engine_coop_installed_fire import (
    _candidate_pairs, _primary, _require_no_fire_side_effects, _wait_fire,
)
from full_engine_coop_installed_map_edge import FEEDBACK_COLOR, FEEDBACK_PRIORITY, UI_MESSAGE_TOP
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_weapon_mode import cycle_once

ROOT = Path(__file__).resolve().parents[1]
SEEDED = re.compile(r"\[co-op entry test\] combat bayonet seeded: mercs=(\d+); gun=(\d+); bayonet=(\d+); "
                    r"mode=(-?\d+); magazine=(\d+)")
PLACED = re.compile(r"\[co-op entry test\] combat bayonet placed: actor=(\d+):(\d+); grid=(-?\d+); "
                    r"enemy=(\d+):(\d+); enemy-grid=(-?\d+)")
SINGLE = 0
BAYONET = 9            # WM_ATTACHED_BAYONET
REJECTED = 2           # CoopTacticalIntentReceiptStatus
APPLIED = 3
GAMEPLAY_REJECTED = 12  # CoopTacticalIntentReceiptReason
STALE_REASONS = (5, 9)  # RevisionMismatch, NotBaselineReady: the view was behind
WORLD_COLS = 160
UNTOUCHED_SECONDS = 1.5
MAX_STALE_RETRIES = 5
# Slice 8, part 5 (D2 c): the line a refusal by the game shows, in the
# strip's old words (ReasonText), and how long no second line may follow.
REFUSAL_LINE = "Command rejected: gameplay rejected"
LANE_WATCH_SECONDS = 1.5


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def parse_seed(text):
    match = SEEDED.search(text)
    if not match:
        return None
    mercs, gun, bayonet, mode, magazine = (int(value) for value in match.groups())
    return {"mercs": mercs, "gun": gun, "bayonet": bayonet, "mode": mode, "magazine": magazine}


def parse_placement(text):
    match = PLACED.search(text)
    if not match:
        return None
    slot, inc, grid, enemy_slot, enemy_inc, enemy_grid = (int(value) for value in match.groups())
    return {"actor": (slot, inc), "grid": grid, "enemy": (enemy_slot, enemy_inc), "enemy_grid": enemy_grid}


def tiles_apart(first_grid, second_grid):
    """The number of king's moves between two tiles."""
    dx = abs(first_grid % WORLD_COLS - second_grid % WORLD_COLS)
    dy = abs(first_grid // WORLD_COLS - second_grid // WORLD_COLS)
    return max(dx, dy)


def armed_with_bayonet(states, gun):
    """Every merc a client controls shows the seeded gun in the bayonet mode, on both clients."""
    assigned = {tuple(actor) for state in states for actor in state.get("assigned", [])}
    if len(assigned) < 2:
        return False
    for state in states:
        actors = {(actor["slot"], actor["inc"]): actor for actor in state["actors"]}
        for identity in assigned:
            actor = actors.get(identity)
            if not actor or actor["weapon_mode"] != BAYONET or actor["primary"]["item"] != gun:
                return False
    return True


def find(state, identity):
    return next((actor for actor in state.get("actors", []) if (actor["slot"], actor["inc"]) == tuple(identity)), None)


def placed_pair(states, placement):
    """The fire probe's candidate for exactly the placed merc and enemy, both clients showing them in place."""
    for sender, shooter, target in _candidate_pairs(states):
        if tuple(shooter) != placement["actor"] or tuple(target) != placement["enemy"]:
            continue
        actors = [find(state, identity) for state in states for identity in (shooter, target)]
        if all(actors) and all(actor["grid"] == grid for actor, grid in
                               zip(actors, (placement["grid"], placement["enemy_grid"]) * 2)):
            return sender, shooter, target
    return None


def snapshot(states, shooter, target):
    return [{"ap": find(state, shooter)["ap"], "primary": _primary(find(state, shooter)),
             "target_life": (find(state, target) or {}).get("life")} for state in states]


def terminal_receipt(probes, guard, sender, command, deadline):
    while time.monotonic() < deadline:
        states = _states(probes, deadline, guard)
        receipt = states[sender].get("receipt") or {}
        if receipt.get("command") == command and receipt.get("status") in (2, 3, 4, 5):
            return receipt
        time.sleep(0.1)
    raise SmokeFailure(f"no final receipt for command {command}")


def require_untouched(probes, guard, sender, shooter, target, before_states, deadline):
    """After a refusal: for a while, nothing spent and the enemy unhurt on both clients."""
    before = [find(state, shooter) for state in before_states]
    lives = [(find(state, target) or {}).get("life") for state in before_states]
    until = time.monotonic() + UNTOUCHED_SECONDS
    while time.monotonic() < until:
        states = _states(probes, deadline, guard)
        if states[sender]["outstanding"] != 0:
            raise SmokeFailure("a refused bayonet attack left the command lock held")
        _require_no_fire_side_effects(states, before, shooter)
        now = [(find(state, target) or {}).get("life") for state in states]
        if now != lives:
            raise SmokeFailure(f"the enemy's life changed after a refused bayonet attack: {lives} -> {now}")
        time.sleep(0.1)


def refusal_lines(reply, text=REFUSAL_LINE):
    """How many of the client's own lane lines (no server sequence) read `text`
    in stock's feedback colour and priority (ScreenFeedback)."""
    return sum(1 for line in reply.get("lines", [])
               if line["seq"] == 0 and line["color"] == FEEDBACK_COLOR and line["priority"] == FEEDBACK_PRIORITY
               and "".join(chr(unit) for unit in line["text"]) == text)


def ui_message_centred(message, text, screen_width):
    """Stock's UI message shows `text`, centred across the screen at UI_MESSAGE_TOP."""
    if not message or not message.get("shown") or message.get("text") != text:
        return False
    x, y, width, height = message["box"]
    return width > 0 and height > 0 and y == UI_MESSAGE_TOP and x == (screen_width - width) // 2


def messages(probe, guard, deadline):
    reply = probe.receive(probe.send("MESSAGES"), ("messages", "error"), deadline, guard)
    if reply.get("kind") != "messages":
        raise SmokeFailure(f"the client did not report its message lane: {reply}")
    return reply


def refusal_shown(probes, guard, sender, before, deadline, screen_width, within=5):
    """A refusal by the game reaches the player once: the sender's lane gains
    one refusal line over `before` and stock's UI message shows it centred; no
    second line follows within LANE_WATCH_SECONDS; the other client shows
    none (receipts are each player's own)."""
    until = min(deadline, time.monotonic() + within)
    reply, lane, centred = {}, False, False
    while time.monotonic() < until and not (lane and centred):
        reply = messages(probes[sender], guard, deadline)
        count = refusal_lines(reply)
        if not lane:
            before = min(before, count)   # an older line may age out (ten seconds)
        if count > before + 1:
            raise SmokeFailure(f"the refusal showed {count - before} new lines in the lane: {reply.get('lines')}")
        lane = lane or count == before + 1
        centred = centred or ui_message_centred(reply.get("ui_message"), REFUSAL_LINE, screen_width)
        if not (lane and centred):
            time.sleep(0.1)
    if not lane:
        raise SmokeFailure(f"the message lane never showed {REFUSAL_LINE!r} for the refusal: {reply.get('lines')}")
    if not centred:
        raise SmokeFailure(f"stock's UI message never showed {REFUSAL_LINE!r} centred: {reply.get('ui_message')}")
    shown = reply.get("ui_message")
    watched, reads = time.monotonic() + LANE_WATCH_SECONDS, 0
    while time.monotonic() < watched:
        count = refusal_lines(messages(probes[sender], guard, deadline))
        reads += 1
        if count > before + 1:
            raise SmokeFailure(f"the same refusal showed again: {count - before} lines")
        time.sleep(0.1)
    elsewhere = refusal_lines(messages(probes[1 - sender], guard, deadline))
    if elsewhere:
        raise SmokeFailure(f"the other client showed the sender's refusal ({elsewhere} lines)")
    return {"lane_lines": before + 1, "ui_message": shown, "watched_reads": reads}


def send_refused(probes, guard, sender, shooter, target, operation, arguments, kind, deadline, observe=None):
    """Send one bayonet attack; it must be refused by the game with no effect.
    `observe` runs as soon as the refusal is in, before the untouched check
    (stock's UI message lasts 1 s + 50 ms a character)."""
    for _ in range(MAX_STALE_RETRIES):
        states = _states(probes, deadline, guard)
        request = probes[sender].send(operation, *arguments)
        reply = probes[sender].receive(request, (kind, "error"), deadline, guard)
        if reply.get("kind") != kind or not reply.get("submitted"):
            raise SmokeFailure(f"the controller declined {operation} in bayonet mode: {reply}")
        receipt = terminal_receipt(probes, guard, sender, reply["command"], deadline)
        if receipt["status"] == REJECTED and receipt["reason"] in STALE_REASONS:
            time.sleep(0.5)
            continue
        if receipt["status"] == APPLIED:
            # The gap itself: record what the server did with it before failing.
            time.sleep(3)
            effect = snapshot(_states(probes, deadline, guard), shooter, target)
            raise SmokeFailure(f"the server applied {operation} in bayonet mode: receipt {receipt}; "
                               f"before {snapshot(states, shooter, target)}; 3 s later {effect}")
        if receipt["status"] != REJECTED or receipt["reason"] != GAMEPLAY_REJECTED:
            raise SmokeFailure(f"{operation} in bayonet mode ended with {receipt}, not a refusal by the game")
        shown = observe() if observe else None
        require_untouched(probes, guard, sender, shooter, target, states, deadline)
        return receipt if shown is None else dict(receipt, shown=shown)
    raise SmokeFailure(f"{operation} in bayonet mode stayed stale after {MAX_STALE_RETRIES} tries")


def control_shot(probes, guard, sender, shooter, target, deadline):
    """The same aimed shot in single mode: applied with ammunition spent."""
    for _ in range(MAX_STALE_RETRIES):
        states = _states(probes, deadline, guard)
        request = probes[sender].send("FIRE", *shooter, *target)
        reply = probes[sender].receive(request, ("fire", "error"), deadline, guard)
        if reply.get("kind") != "fire" or not reply.get("submitted"):
            raise SmokeFailure(f"the controller declined the single shot: {reply}")
        result, evidence = _wait_fire(probes, guard, sender, reply["command"], shooter, target, states,
                                      min(deadline, time.monotonic() + 30.0))
        if result == "stale":
            time.sleep(0.5)
            continue
        if result != "applied":
            raise SmokeFailure("the single shot at the same enemy was refused too; "
                               "the bayonet refusals prove nothing")
        return evidence
    raise SmokeFailure(f"the single shot stayed stale after {MAX_STALE_RETRIES} tries")


def cycle_to(probes, guard, owner, identity, wanted, deadline):
    path = []
    for _ in range(12):
        status, mode = cycle_once(probes, guard, owner, identity, deadline)
        path.append([status, mode])
        if status == APPLIED and mode == wanted:
            return path
        if status not in (APPLIED, REJECTED):
            break
        time.sleep(0.2)
    raise SmokeFailure(f"the stock mode change never reached mode {wanted}: {path}")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("bayonet probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-bayonet-"))
    print(f"Installed bayonet logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_bayonet_refusal_two_tiles_from_native_enemy",
                "seeded_native_fixture": True, "physical_input_verified": False, "paint_verified": False,
                "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_COMBAT_BAYONET="1"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients)
        wait_for_marker(server, "[co-op entry test] combat bayonet placed", timeout)
        seed, placement = parse_seed(log_text(server)), parse_placement(log_text(server))
        if not seed or seed["mode"] != BAYONET or seed["magazine"] <= 0:
            raise SmokeFailure(f"the bayonet seed is unusable: {seed}")
        if not placement or tiles_apart(placement["grid"], placement["enemy_grid"]) != 2:
            raise SmokeFailure(f"the merc was not placed two tiles from the enemy: {placement}")
        evidence["seed"], evidence["placement"] = seed, placement
        probes = [_Probe(client) for client in clients]
        deadline = time.monotonic() + timeout
        pair = None
        while pair is None:
            states = _states(probes, deadline, guard)
            if armed_with_bayonet(states, seed["gun"]) and all(state["outstanding"] == 0 for state in states):
                pair = placed_pair(states, placement)
            if pair is None:
                if time.monotonic() > deadline:
                    raise SmokeFailure("the clients never showed the placed merc, armed with the bayonet, "
                                       "able to attack the placed enemy")
                time.sleep(0.2)
        sender, shooter, target = pair
        evidence["sender"] = sender + 1
        evidence["before"] = snapshot(states, shooter, target)
        width = cursor_reply(probes[sender], guard, deadline)["screen"][0]
        before = refusal_lines(messages(probes[sender], guard, deadline))
        evidence["aimed_fire"] = send_refused(
            probes, guard, sender, shooter, target, "FIRE", (*shooter, *target), "fire", deadline,
            observe=lambda before=before: refusal_shown(probes, guard, sender, before, deadline, width))
        before = refusal_lines(messages(probes[sender], guard, deadline))
        evidence["fire_at_tile"] = send_refused(
            probes, guard, sender, shooter, target, "FIRE_TILE", (*shooter, placement["enemy_grid"], 0),
            "fire_tile", deadline,
            observe=lambda before=before: refusal_shown(probes, guard, sender, before, deadline, width))
        evidence["to_single"] = cycle_to(probes, guard, sender, shooter, SINGLE, deadline)
        shot = control_shot(probes, guard, sender, shooter, target, deadline)
        evidence["control"] = shot
        after = refusal_lines(messages(probes[sender], guard, deadline))
        if after > evidence["fire_at_tile"]["shown"]["lane_lines"]:
            raise SmokeFailure(f"the applied control shot added a refusal line: {after}")
        evidence["control_lane_lines"] = after
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: two tiles from enemy {target[0]}:{target[1]}, merc {shooter[0]}:{shooter[1]}'s bayonet was "
              f"refused for the aimed fire and the fire at the enemy's tile, nothing spent; each refusal showed "
              f"once, {REFUSAL_LINE!r} in the sender's lane and stock's centred UI message, none on the other "
              f"client; in single mode the same shot spent {shot['ammo_spent']} round(s) on both clients and "
              f"added no refusal line.", flush=True)
        return 0
    except Exception as error:
        evidence["passed"] = False
        evidence["failure"] = str(error)
        print(f"Installed bayonet probe failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "bayonet-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
