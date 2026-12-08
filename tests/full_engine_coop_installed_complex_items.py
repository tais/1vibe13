#!/usr/bin/env python3
"""Installed campaign loot the co-op inventory used to refuse.

Two clients win the starter battle (seeded) and A9 stays loaded for peaceful
play. The test host gives the first player merc a gun from the game data with
an attachment fitted through the stock attach, a key and a grenade, and drops
a second grenade at that merc's feet. The owner's private inventory view then
lists all three as ordinary (movable) rather than complex, and the owner picks
the grounded grenade up with stock's hand (11.16): Space selects the merc and a
click on his own tile picks up the top item there; the authority places it as
stock's AutoPlaceObject does (SoldierGetItemFromWorld), so the probe checks
the merc's grenades grew by one wherever stock put it. With --walk (11.23) the
grenade lies a few steps away instead: the mouse rests on it until stock's
hand shows (after 1.5 s), and one click walks the merc there and picks it up
on arrival. Seeded fixture; queued Screen input, not physical OS input or
painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_cursor import PICKUP_COMBAT, click, cursor_of, mouse_at, wait_cursor
from full_engine_coop_installed_door_actions import owner_of
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _actor, _states
from full_engine_coop_installed_npc_dialogue import wait_inventory_ui
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
SEEDED = re.compile(r"\[co-op entry test\] complex items seeded: actor=(\d+):(\d+); gun=(\d+); attachment=(\d+); "
                    r"attached=(\d+); key=(\d+); grenade=(\d+); pocket=(-?\d+)(?:; grid=(\d+); ground-grid=(\d+))?")
ORDINARY = 1
POCKETS = range(14, 55)


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--walk", action="store_true",
                        help="the grenade lies a few steps away; stock's hand walks the merc there (11.23)")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def parse_seed(text):
    match = SEEDED.search(text)
    if not match:
        return None
    values = [None if value is None else int(value) for value in match.groups()]
    slot, inc, gun, attachment, attached, key, grenade, pocket, grid, ground_grid = values
    return {"actor": (slot, inc), "gun": gun, "attachment": attachment, "attached": attached, "key": key,
            "grenade": grenade, "pocket": pocket, "grid": grid, "ground_grid": ground_grid}


def inventory_of(state, identity):
    for inventory in state.get("inventories", []):
        if tuple(inventory["actor"]) == identity:
            return inventory
    return None


def loot_support(inventory, seed):
    """{item: support} for the seeded items in the merc's slots."""
    wanted = {seed["gun"], seed["key"], seed["grenade"]}
    return {slot["item"]: slot["support"] for slot in inventory["slots"] if slot["item"] in wanted}


def ground_grenade(inventory, item):
    for ground in inventory.get("ground", {}).get("items", []):
        if ground["summary"]["item"] == item:
            return tuple(ground["id"]), ground["summary"]
    return None, None


def carried(inventory, item):
    """How many of the item the merc carries, over all his slots."""
    return sum(slot["count"] for slot in inventory["slots"] if slot["item"] == item)


def marked(inventory, grid):
    """The merc's private view marks loot on that tile (location only)."""
    return any(marker["grid"] == grid for marker in inventory.get("nearby_loot", {}).get("markers", []))


def receipts_seen(seen, state, previous):
    """Adds the owner's newest receipt, when newer than `previous`, to `seen`
    ({command: status}); the final status of a command wins."""
    receipt = state.get("receipt") or {}
    command = receipt.get("command") or 0
    if command > previous:
        seen[command] = receipt.get("status")
    return seen


def walk_pickup(probes, owner, guard, deadline, identity, seed, inventory, evidence):
    """Stock's hand over a pool a few steps away (11.23): the mouse rests on it
    until the OK hand shows, one click walks the merc there, and the client
    picks the top item up once he stands on it."""
    probe, pool = probes[owner], seed["ground_grid"]
    centred = probe.receive(probe.send("CENTER", pool), ("center", "error"), deadline, guard)
    if centred.get("kind") != "center" or not centred.get("centred"):
        raise SmokeFailure(f"client {owner} could not look at the grenade's tile: {centred}")
    point, until = None, min(deadline, time.monotonic() + 15)
    while point is None and time.monotonic() < until:
        reply = probe.receive(probe.send("GRID_POINT", pool), ("grid_point", "error"), deadline, guard)
        point = tuple(reply["point"]) if reply.get("found") else None
        if point is None:
            time.sleep(0.2)
    if point is None:
        raise SmokeFailure(f"the grenade's tile {pool} never showed on the map view")
    before = carried(inventory, seed["grenade"])
    previous = (_states(probes, deadline, guard)[owner].get("receipt") or {}).get("command") or 0
    rested_from = time.monotonic()
    mouse_at(probe, guard, deadline, *point)
    first = cursor_of(probe, guard, deadline)
    wait_cursor(probe, guard, deadline, PICKUP_COMBAT, within=15)
    rested = time.monotonic() - rested_from
    walk = {"point": list(point), "first_cursor": first, "rested_seconds": round(rested, 2), "grenades_before": before}
    evidence["walk"] = walk
    if first == PICKUP_COMBAT or rested < 1.5:
        raise SmokeFailure(f"stock's hand showed before the mouse rested 1.5 s on the pool: {walk}")
    click(probe, guard, deadline, *point, "LEFT")
    tiles, seen = [[seed["grid"]], [seed["grid"]]], {}
    while time.monotonic() < deadline:
        states = _states(probes, deadline, guard)
        for index, state in enumerate(states):
            grid = _actor(state, identity)["grid"]
            if grid != tiles[index][-1]:
                tiles[index].append(grid)
        receipts_seen(seen, states[owner], previous)
        inventory = inventory_of(states[owner], identity)
        if carried(inventory, seed["grenade"]) == before + 1 and not marked(inventory, pool):
            break
        if any(status in (2, 4, 5) for status in seen.values()):
            raise SmokeFailure(f"the walk or the pickup was refused: {seen}; tiles {tiles}")
        time.sleep(0.1)
    else:
        raise SmokeFailure(f"the merc never picked the grenade up after the hand click: {seen}; tiles {tiles}")
    walk.update({"tiles": tiles, "receipts": {str(command): status for command, status in seen.items()},
                 "grenades_after": before + 1,
                 "grenade_slots_after": [slot["slot"] for slot in inventory["slots"] if slot["item"] == seed["grenade"]]})
    if any(path[-1] != pool or len(path) < 2 for path in tiles):
        raise SmokeFailure(f"both clients must show the merc walking onto the pool's tile: {tiles}")
    applied = sorted(command for command, status in seen.items() if status == 3)
    if len(applied) < 2:
        raise SmokeFailure(f"one click must send the walk and then the pickup, both applied: {seen}")
    return walk


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("complex-items probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-complex-items-"))
    print(f"Installed complex-items logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_attached_gun_key_grenade", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False, "attempts": []}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_COMPLEX_ITEMS="walk" if args.walk else "1"))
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
            time.sleep(0.2)
        wait_for_marker(server, "[co-op entry test] complex items seeded", timeout)
        seed = parse_seed(log_text(server))
        if (not seed or not seed["attached"] or seed["pocket"] not in POCKETS or
                (args.walk and (seed["ground_grid"] is None or seed["ground_grid"] == seed["grid"]))):
            raise SmokeFailure(f"the complex-items seed is unusable: {seed}")
        evidence["seed"] = {key: list(value) if isinstance(value, tuple) else value for key, value in seed.items()}
        identity = seed["actor"]
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            states = _states(probes, deadline, guard)
            owner = owner_of(states, identity)
            inventory = inventory_of(states[owner], identity)
            support = loot_support(inventory, seed) if inventory else {}
            if args.walk:
                grid_item = bool(inventory) and marked(inventory, seed["ground_grid"])
            else:
                grid_item, _ = ground_grenade(inventory, seed["grenade"]) if inventory else (None, None)
            if len(support) == 3 and grid_item:
                break
            time.sleep(0.2)
        else:
            raise SmokeFailure(f"the owner never saw the seeded loot and the grounded grenade: {support}")
        evidence["support"] = support
        if any(value != ORDINARY for value in support.values()):
            raise SmokeFailure(f"seeded campaign loot is still complex in the owner's view: {support}")
        # Stock's hand (11.16): Space to the merc, then clicks on his own tile
        # until the grounded grenade is taken (other loot may lie on top); the
        # authority places each item as stock's AutoPlaceObject does.
        from full_engine_coop_installed_attach import select_merc
        probe = probes[owner]
        select_merc(probe, guard, identity, len(states[owner]["assigned"]), timeout)
        before = carried(inventory, seed["grenade"])
        evidence["grenades_before"] = before
        if args.walk:
            walk_pickup(probes, owner, guard, deadline, identity, seed, inventory, evidence)
        else:
            for _ in range(6):
                inventory = inventory_of(_states(probes, deadline, guard)[owner], identity)
                if not ground_grenade(inventory, seed["grenade"])[0]:
                    break
                ui = wait_inventory_ui(probe, guard, lambda ui: not ui["open"] and ui["outstanding"] == 0 and
                                       tuple(ui["actor"]) == identity, timeout, "the merc idle with the panel down")
                previous = (ui.get("receipt") or {}).get("command", 0)
                reply = probe.receive(probe.send("FEET_CLICK", *identity, ui["inventory_revision"]),
                                      ("feet_click", "error"), deadline, guard)
                attempt = {"reply": reply}
                evidence["attempts"].append(attempt)
                if reply.get("kind") != "feet_click" or not reply.get("queued"):
                    raise SmokeFailure(f"the click on the merc's tile was not queued: {reply}")
                receipt = None
                answered_by = min(deadline, time.monotonic() + 30)
                while time.monotonic() < answered_by:
                    current = (_states(probes, deadline, guard)[owner].get("receipt") or {})
                    if current.get("command", 0) > previous and current.get("status") in (2, 3, 4, 5):
                        receipt = current
                        break
                    time.sleep(0.1)
                attempt["receipt"] = receipt
                if receipt is None:
                    raise SmokeFailure("the click on the merc's tile sent no pickup: no receipt within 30 s")
                if receipt["status"] != 3:
                    raise SmokeFailure(f"the pickup was refused: {receipt}")
            else:
                raise SmokeFailure(f"six clicks never took the grounded grenade: {evidence['attempts']}")
        while time.monotonic() < deadline:
            inventory = inventory_of(_states(probes, deadline, guard)[owner], identity)
            if carried(inventory, seed["grenade"]) == before + 1 and not ground_grenade(inventory, seed["grenade"])[0]:
                break
            time.sleep(0.2)
        else:
            raise SmokeFailure("the picked-up grenade never showed in the merc's inventory")
        picked = [slot["slot"] for slot in inventory["slots"] if slot["item"] == seed["grenade"]]
        evidence["grenade_slots_after"] = picked
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        if args.walk:
            walk = evidence["walk"]
            print(f"PASS: the mouse rested {walk['rested_seconds']} s on the grenade {seed['ground_grid']} before "
                  f"stock's hand showed; one click walked the merc {walk['tiles'][owner]} and picked it up, stock's "
                  f"placement putting it in slot(s) {picked} ({before} -> {before + 1} grenades).", flush=True)
            return 0
        print(f"PASS: a gun with a fitted attachment, a key and a grenade are ordinary in the owner's view; a "
              f"click on the merc's tile picked the grounded grenade up and stock's placement put it in slot(s) "
              f"{picked} ({before} -> {before + 1} grenades).", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed complex items failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "complex-items-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
