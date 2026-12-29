#!/usr/bin/env python3
"""Installed worn gear: a merc takes off what they wear, with all it holds.

Two clients win the starter battle (seeded) and stay in A9. One merc who wears
load-bearing gear (a vest, a thigh rig or a pack, as hired) with something in its
pockets is then handled with the mouse alone, as in stock:

1. What the merc holds goes to the ground: hold it, click a tile beside them.
2. The gear comes off into the empty hand. Its pockets are empty then: what they
   held is inside.
3. It goes on again, and every pocket holds what it held.
4. Held from where it is worn, it goes to the ground, onto the tile that already
   has the merc's weapon.
5. Two clicks on that tile with stock's hand pick both up: the gear is worn
   again with what it held, the weapon is back in the hand.

At the end the merc carries exactly what they carried before.

Queued mouse input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_attach import select_merc
from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_containers import choose_first
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _actor, _states
from full_engine_coop_installed_npc_dialogue import inventory_ui, wait_inventory_ui, walk_onto
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
ORDINARY = 1            # CoopInventorySlotSupport::OrdinarySwappable
HAND = 5
NOTHING_HELD = 0xFFFF
# Which pockets belong to what is worn in slots 7 to 11 (stock's icLBE).
POCKETS = {7: (21, 22, *range(25, 35)), 8: (23, *range(35, 39)), 9: (24, *range(39, 43)),
           10: (14, 15, 16, *range(43, 47)), 11: (*range(17, 21), *range(47, 55))}
ATTEMPTS = 6            # a click can meet a server state that has just moved on


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=240)
    args = parser.parse_args(argv)
    if args.timeout_seconds <= 0:
        parser.error("--timeout-seconds must be positive")
    return args


def carried(inventory):
    """slot -> (item, count, condition, total) of everything the merc carries."""
    return {slot["slot"]: (slot["item"], slot["count"], slot["condition"], slot["resource_total"])
            for slot in inventory["slots"] if slot["item"] and slot["count"]}


def lying(inventory):
    """The items on the ground within the merc's reach, from the top down."""
    return [item["summary"]["item"] for item in inventory["ground"]["items"]]


def held_by_gear(inventory, worn):
    """What the pockets of the gear in slot `worn` hold."""
    return {slot: entry for slot, entry in carried(inventory).items() if slot in POCKETS[worn]}


def inventory_of(state, identity):
    return next((entry for entry in state["inventories"] if tuple(entry["actor"]) == tuple(identity)), None)


def candidates(states):
    """(owner, merc, worn slot): something in the hand, filled gear, bare ground; what holds most comes first."""
    found = []
    for owner, state in enumerate(states):
        for inventory in state["inventories"]:
            merc = tuple(inventory["actor"])
            slots = {slot["slot"]: slot for slot in inventory["slots"]}
            actor = _actor(state, merc)
            if not inventory["new_inventory"] or slots[HAND]["support"] != ORDINARY or actor["life"] < 15 or \
                    actor["level"] != 0 or lying(inventory):
                continue
            for worn, pockets in POCKETS.items():
                inside = held_by_gear(inventory, worn)
                if slots[worn]["support"] == ORDINARY and inside and \
                        all(slots[pocket]["support"] == ORDINARY for pocket in inside):
                    found.append((len(inside), owner, merc, worn))
    return [entry[1:] for entry in sorted(found, key=lambda entry: (-entry[0], entry[1:]))]


class Hands:
    """One player's mouse on one merc's open panel and the ground beside them."""

    def __init__(self, probes, guard, owner, merc, timeout):
        self.probes, self.guard, self.owner, self.merc = probes, guard, owner, merc
        self.timeout, self.probe = timeout, probes[owner]
        self.deadline = time.monotonic() + timeout

    def state(self):
        return _states(self.probes, self.deadline, self.guard)[self.owner]

    def inventory(self):
        return inventory_of(self.state(), self.merc)

    def receipt(self):
        return inventory_ui(self.probe, self.guard, self.timeout).get("receipt") or {}

    def point(self, command, value):
        until = min(self.deadline, time.monotonic() + 20)
        while time.monotonic() < until:
            reply = self.probe.receive(self.probe.send(command, value), (command.lower(), "error"), self.deadline, self.guard)
            if reply.get("found"):
                return tuple(reply["point"])
            time.sleep(0.2)
        raise SmokeFailure(f"{command} {value} never showed: {reply}")

    def screenshot(self):
        self.probe.receive(self.probe.send("SCREENSHOT"), ("screenshot", "error"), self.deadline, self.guard)
        time.sleep(1)

    def hold(self, slot):
        """Clicks a slot with nothing held: the item sticks to the cursor."""
        ui = wait_inventory_ui(self.probe, self.guard, lambda now: now["open"] and now["outstanding"] == 0 and
                               now["actions_enabled"], self.timeout, "the merc's open panel")
        if ui["source"] == slot:
            return
        if ui["source"] != NOTHING_HELD:
            raise SmokeFailure(f"slot {ui['source']} is held already")
        click(self.probe, self.guard, self.deadline, *self.point("SLOT_POINT", slot), "LEFT")
        wait_inventory_ui(self.probe, self.guard, lambda now: now["open"] and now["source"] == slot, self.timeout,
                          f"what is in slot {slot} on the cursor")

    def ground_point(self):
        """A bare point on a tile beside the merc, off the panel."""
        state = self.state()
        grid, columns = _actor(state, self.merc)["grid"], state["columns"]
        busy = {actor["grid"] for actor in state["actors"] if actor["life"] > 0}
        for step in (columns, 1, -1, -columns, columns + 1, columns - 1, 1 - columns, -1 - columns):
            if grid + step in busy:
                continue
            reply = self.probe.receive(self.probe.send("GRID_POINT", grid + step), ("grid_point", "error"),
                                       self.deadline, self.guard)
            if reply.get("found"):
                return tuple(reply["point"])
        raise SmokeFailure(f"no free tile beside the merc on {grid} shows above the panel")

    def act(self, what, aim, done, hold=None, then=None):
        """One mouse action until the server carried it out: `done(inventory)`."""
        for _ in range(ATTEMPTS):
            if hold is not None:
                self.hold(hold)
            before = self.receipt().get("command", 0)
            click(self.probe, self.guard, self.deadline, *aim(), "LEFT")
            if then is not None:
                then()
            until, receipt = min(self.deadline, time.monotonic() + 30), {}
            while time.monotonic() < until:
                state = self.state()
                inventory = inventory_of(state, self.merc)
                receipt = state.get("receipt") or {}
                if not state["outstanding"] and done(inventory):
                    return inventory
                if receipt.get("command", 0) > before and receipt.get("status") in (2, 4, 5):
                    break
                time.sleep(0.1)
            else:
                raise SmokeFailure(f"{what}: nothing came of it; receipt {receipt}, carried {carried(self.inventory())}, "
                                   f"on the ground {lying(self.inventory())}")
            time.sleep(0.5)
        raise SmokeFailure(f"{what}: refused {ATTEMPTS} times, last {receipt}")


def handle_gear(hands, worn, evidence):
    start = carried(hands.inventory())
    inside = held_by_gear(hands.inventory(), worn)
    rest = {slot: entry for slot, entry in start.items() if slot not in inside and slot not in (worn, HAND)}
    gear, weapon = start[worn], start[HAND]
    evidence["merc"] = {"actor": hands.merc, "worn": worn, "gear": gear, "inside": inside, "hand": weapon}

    def slot_point(slot):
        return lambda: hands.point("SLOT_POINT", slot)

    # 1. The hand is emptied onto the ground.
    hands.act("the drop from the hand", hands.ground_point,
              lambda now: HAND not in carried(now) and lying(now) == [weapon[0]], hold=HAND)
    # 2. Off, into the hand.
    now = hands.act("taking the gear off", slot_point(HAND), lambda now: worn not in carried(now) and HAND in carried(now),
                    hold=worn)
    if carried(now) != {**rest, HAND: carried(now)[HAND]} or carried(now)[HAND][0] != gear[0]:
        raise SmokeFailure(f"with the gear off the merc carries {carried(now)}, not {rest} and the gear")
    hands.screenshot()
    # 3. On again.
    now = hands.act("putting the gear on", slot_point(worn), lambda now: HAND not in carried(now) and worn in carried(now),
                    hold=HAND)
    if carried(now) != {**rest, **inside, worn: gear}:
        raise SmokeFailure(f"with the gear on again the merc carries {carried(now)}, not {({**rest, **inside, worn: gear})}")
    # 4. Down, beside the weapon.
    now = hands.act("the drop of the worn gear", hands.ground_point, lambda now: worn not in carried(now), hold=worn)
    if carried(now) != rest or sorted(lying(now)) != sorted((weapon[0], gear[0])):
        raise SmokeFailure(f"after the drop the merc carries {carried(now)}, not {rest}; on the ground {lying(now)}")
    evidence["on_the_ground"] = lying(now)
    hands.screenshot()
    # 5. Up again, with stock's hand.
    for left in (1, 0):
        now = hands.act("picking up", lambda: hands.point("GRID_POINT", _actor(hands.state(), hands.merc)["grid"]),
                        lambda now, left=left: len(lying(now)) == left,
                        # Of two things stock's menu asks which.
                        then=(lambda: choose_first(hands.probe, hands.guard, hands.deadline, 2)) if left else None)
    if carried(now) != start:
        raise SmokeFailure(f"the merc carries {carried(now)}, not {start}")
    hands.screenshot()
    return len(inside)


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the gear probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-gear-"))
    print(f"Installed gear logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "worn_gear", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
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
        time.sleep(3)
        states = _states(probes, time.monotonic() + timeout, guard)
        found = candidates(states)
        if not found:
            raise SmokeFailure("no merc wears filled gear with something in the hand and bare ground below: "
                               f"{[(entry['actor'], carried(entry)) for state in states for entry in state['inventories']]}")
        owner, merc, worn = found[0]
        evidence["owner"] = owner
        select_merc(probes[owner], guard, merc, len(states[owner]["assigned"]), timeout)
        # Away from the others, whose bodies hide the tile the things will lie on.
        start, columns = _actor(states[owner], merc)["grid"], states[owner]["columns"]
        evidence["alone"] = walk_onto(probes, guard, owner, _actor(states[owner], merc),
                                      [start + rows * columns + cols for rows, cols in
                                       ((5, 0), (5, 2), (4, 4), (5, -2), (0, 5), (2, 5), (0, -5), (-5, 0))],
                                      timeout, "the merc could not walk away from the others")
        states = _states(probes, time.monotonic() + timeout, guard)
        hands = Hands(probes, guard, owner, merc, timeout)
        centred = probes[owner].receive(probes[owner].send("CENTER", _actor(states[owner], merc)["grid"]),
                                        ("center", "error"), hands.deadline, guard)
        if not centred.get("centred"):
            raise SmokeFailure(f"the camera could not be put on the merc: {centred}")
        closed = wait_inventory_ui(probes[owner], guard, lambda ui: not ui["open"] and ui["outstanding"] == 0 and
                                   tuple(ui["actor"]) == merc, timeout, "the merc's closed panel")
        reply = probes[owner].receive(probes[owner].send("INVENTORY_INPUT", 1, *merc, NOTHING_HELD,
                                                         closed["inventory_revision"]),
                                      ("inventory_input", "error"), hands.deadline, guard)
        if not reply.get("queued"):
            raise SmokeFailure(f"` was not queued: {reply}")
        filled = handle_gear(hands, worn, evidence)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: the merc took off the gear worn in slot {worn} with {filled} things in its pockets, put it on again, "
              f"dropped it onto the tile where the weapon lay already, and two clicks brought both back exactly as they "
              f"were.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed gear failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "gear-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
