#!/usr/bin/env python3
"""Installed stock attach through the shipping controller.

Two clients win the starter battle (seeded) and A9 stays loaded for peaceful
play. The test host puts a gun from the game data in a merc's hand and an
attachment that gun accepts in a pocket. The owner fits it with stock's item
cursor (11.13): ` opens the inventory, a click on the pocket holds the
attachment, a click on the gun in the hand opens stock's item box, and a click
on the attachment's place there fits it, all as queued Screen input. A place it
does not fit into is refused, and the attachment stays on the cursor. The server
runs the stock attach. The receipt is Applied, the gun
carries the attachment on the server, and the owner's private view shows the
pocket empty. Seeded fixture; queued Screen input, not physical OS input or
painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_complex_items import inventory_of
from full_engine_coop_installed_door_actions import owner_of
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_npc_dialogue import inventory_ui, wait_inventory_ui
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
SEEDED = re.compile(r"\[co-op entry test\] attach seeded: actor=(\d+):(\d+); gun=(\d+); attachment=(\d+); pocket=(\d+)")
FITTED_MARKER = "[co-op entry test] attachment fitted"
HAND = 5  # native HANDPOS (slot 0 is the helmet)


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
    slot, inc, gun, attachment, pocket = (int(value) for value in match.groups())
    return {"actor": (slot, inc), "gun": gun, "attachment": attachment, "pocket": pocket}


def select_merc(probe, guard, identity, assigned, timeout):
    """Tab (stock's next merc) until the owner's Screen selects the merc."""
    for _ in range(assigned + 1):
        ui = inventory_ui(probe, guard, timeout)
        if ui["ready"] and tuple(ui["actor"]) == tuple(identity):
            return ui
        reply = probe.receive(probe.send("SELECT_NEXT_INPUT"), ("select_next_input", "error"),
                              time.monotonic() + timeout, guard)
        if not reply.get("queued"):
            raise SmokeFailure(f"Tab was not queued: {reply}")
        deadline = time.monotonic() + timeout
        while tuple(inventory_ui(probe, guard, timeout)["actor"]) == tuple(ui["actor"]):
            if time.monotonic() > deadline:
                raise SmokeFailure("Tab did not select another merc")
            time.sleep(0.2)
    raise SmokeFailure(f"Tab never selected the seeded merc {identity}")


HELD_ITEM_CURSOR = 14  # FullEngineCoopClientCursor::HeldItem


def held_cursor(probe, guard, item, timeout):
    """The cursor shows the held item's picture (stock's item cursor, 11.19)."""
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        last = probe.receive(probe.send("CURSOR"), ("cursor", "error"), deadline, guard)
        if (last.get("cursor") == HELD_ITEM_CURSOR and last.get("held_item") == item and
                last.get("held_picture") != [0, 0] and last.get("extern_picture") == last.get("held_picture")):
            return last
        time.sleep(0.1)
    raise SmokeFailure(f"the cursor never showed the held item's picture: {last}")


def item_box(probe, guard, timeout, predicate, what):
    """Stock's item box on the owner's screen (CoopClientItemBox.h)."""
    from full_engine_coop_installed_auto_bandage import wait_ui
    deadline = time.monotonic() + timeout
    return wait_ui(probe, guard, deadline, lambda value: predicate(value["item_box"]), what)["item_box"]


def places_to_try(box):
    """The places of the box that stock shows, without those it has no picture for."""
    return [tuple(place) for place in box["places"] if place != [-1, -1]]


def slot_item(inventory, slot):
    return next((entry["item"] for entry in inventory["slots"] if entry["slot"] == slot), None)


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("attach probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-attach-"))
    print(f"Installed attach logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_stock_attach", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_ATTACH="1"))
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
        wait_for_marker(server, "[co-op entry test] attach seeded", timeout)
        seed = parse_seed(log_text(server))
        if not seed:
            raise SmokeFailure("the attach seed line is malformed")
        evidence["seed"] = {key: list(value) if isinstance(value, tuple) else value for key, value in seed.items()}
        identity = seed["actor"]
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            states = _states(probes, deadline, guard)
            owner = owner_of(states, identity)
            inventory = inventory_of(states[owner], identity)
            if inventory and slot_item(inventory, HAND) == seed["gun"] and slot_item(inventory, seed["pocket"]) == seed["attachment"]:
                break
            time.sleep(0.2)
        else:
            seen = {slot: slot_item(inventory, slot) for slot in (HAND, seed["pocket"])} if inventory else None
            raise SmokeFailure(f"the owner never saw the seeded gun and attachment: {seen}")
        # Stock's item cursor (11.13): select the merc, open the inventory with
        # `, hold the attachment and click the gun with it.
        probe = probes[owner]
        select_merc(probe, guard, identity, len(states[owner]["assigned"]), timeout)
        closed = wait_inventory_ui(probe, guard, lambda ui: not ui["open"] and ui["outstanding"] == 0 and
                                   tuple(ui["actor"]) == tuple(identity), timeout, "the merc's closed inventory")
        revision = closed["inventory_revision"]
        previous = (closed.get("receipt") or {}).get("command", 0)
        for action, slot, predicate, what in (
                (1, 0xFFFF, lambda ui: ui["open"], "the open inventory"),
                (2, seed["pocket"], lambda ui: ui["open"] and ui["source"] == seed["pocket"], "the attachment held")):
            reply = probe.receive(probe.send("INVENTORY_INPUT", action, *identity, slot, revision),
                                  ("inventory_input", "error"), deadline, guard)
            if not reply.get("queued"):
                raise SmokeFailure(f"inventory input {action} was not queued: {reply}")
            wait_inventory_ui(probe, guard, predicate, timeout, what)
        # Stock's item cursor (11.19): the held attachment's own picture.
        evidence["held_cursor"] = held_cursor(probe, guard, seed["attachment"], timeout)
        reply = probe.receive(probe.send("ATTACH_INPUT", *identity, seed["pocket"], HAND, revision),
                              ("attach_input", "error"), deadline, guard)
        evidence["reply"] = reply
        if reply.get("kind") != "attach_input" or not reply.get("queued"):
            raise SmokeFailure(f"the click on the gun was not queued: {reply}")
        from full_engine_coop_installed_cursor import click
        box = item_box(probe, guard, timeout, lambda now: now["kind"] == "box" and now["item"] == seed["gun"],
                       "stock's box of the gun")
        evidence["box"], evidence["tried"] = box, []
        receipt = None
        for place in places_to_try(box):
            click(probe, guard, deadline, *place, "LEFT")
            current = {}
            while time.monotonic() < deadline:
                current = _states(probes, deadline, guard)[owner].get("receipt") or {}
                if current.get("command", 0) > previous and current.get("status") in (2, 3, 4, 5):
                    break
                time.sleep(0.1)
            evidence["tried"].append({"at": place, "receipt": current})
            previous, receipt = current.get("command", 0), current
            if current.get("status") == 3:
                break
            # Refused there: it still hangs on the cursor, as in stock.
            wait_inventory_ui(probe, guard, lambda ui: ui["open"] and ui["source"] == seed["pocket"], timeout,
                              "the attachment still held after a refusal")
        evidence["receipt"] = receipt
        if not receipt or receipt["status"] != 3:
            raise SmokeFailure(f"the attach was not applied: {receipt}")
        wait_for_marker(server, FITTED_MARKER, timeout)
        while time.monotonic() < deadline:
            inventory = inventory_of(_states(probes, deadline, guard)[owner], identity)
            if slot_item(inventory, seed["pocket"]) == 0 and slot_item(inventory, HAND) == seed["gun"]:
                break
            time.sleep(0.2)
        else:
            raise SmokeFailure("the owner's view never showed the attachment gone from its pocket")
        item_box(probe, guard, timeout, lambda now: now["kind"] == "box", "the box, still open on the changed gun")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: the owner held attachment {seed['attachment']} and clicked gun {seed['gun']} with it "
              "and a place in stock's item box; the server's gun carries it and the pocket is empty in the owner's view.",
              flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed attach failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "attach-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
