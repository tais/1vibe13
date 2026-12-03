#!/usr/bin/env python3
"""Installed unload: stock's Shift+right-click on a gun empties its magazine.

Two clients win the starter battle (seeded) and A9 stays loaded for peaceful
play. A merc's owner selects the merc with Space, opens his panel with ` and
Shift+right-clicks his loaded hand gun, as stock's merc panel does
(SMInvClickCallback: EmptyWeaponMagazine; 11.18), all as queued Screen input.
Both clients show the gun empty, and the owner's view shows the magazine (the
gun's ammo item) in a pocket or at the merc's feet. Queued Screen input, not
physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _states, _actor
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
HAND = 5  # native HANDPOS
APPLIED, TERMINAL_REFUSALS = 3, (2, 4, 5)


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


def magazines(state, merc, ammo_item):
    """{place: count} of the ammo item in the owner's view of the merc: pockets
    ("pocket N", by stack count) and its feet ("feet", by object)."""
    found = {}
    for inventory in state.get("inventories", []):
        if tuple(inventory.get("actor", ())) != tuple(merc):
            continue
        for slot in inventory.get("slots", []):
            if slot["slot"] != HAND and slot["item"] == ammo_item and slot["count"] > 0:
                found[f"pocket {slot['slot']}"] = slot["count"]
        feet = sum(1 for ground in inventory.get("ground", {}).get("items", [])
                   if ground["summary"]["item"] == ammo_item)
        if feet:
            found["feet"] = feet
    return found


def new_magazine(before, after):
    """The place that gained a magazine, or None."""
    for place, count in after.items():
        if count > before.get(place, 0):
            return place
    return None


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("unload probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-unload-"))
    print(f"Installed unload logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "peaceful_hand_gun_unload", "seeded_native_fixture": False,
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
            time.sleep(0.2)
        time.sleep(3)
        states = _states(probes, deadline, guard)
        owner = 0
        merc = next((tuple(actor) for actor in states[owner]["assigned"]
                     if _actor(states[owner], tuple(actor))["life"] > 0 and
                     _actor(states[owner], tuple(actor))["primary"]["ammo_count"] > 0), None)
        if not merc:
            raise SmokeFailure("the player has no merc with a loaded gun in hand")
        before = _actor(states[owner], merc)["primary"]
        stored = magazines(states[owner], merc, before["ammo_item"])
        evidence["merc"], evidence["before"], evidence["stored_before"] = list(merc), dict(before), stored
        applied = None
        # Stock's merc panel (11.18): Space to the merc, ` for his panel, then a
        # Shift+right-click on the gun in his hand.
        from full_engine_coop_installed_attach import select_merc
        from full_engine_coop_installed_npc_dialogue import wait_inventory_ui
        probe = probes[owner]
        select_merc(probe, guard, merc, len(states[owner]["assigned"]), timeout)
        closed = wait_inventory_ui(probe, guard, lambda ui: not ui["open"] and ui["outstanding"] == 0 and
                                   tuple(ui["actor"]) == merc, timeout, "the merc's closed panel")
        opened = probe.receive(probe.send("INVENTORY_INPUT", 1, *merc, 0xFFFF, closed["inventory_revision"]),
                               ("inventory_input", "error"), deadline, guard)
        if not opened.get("queued"):
            raise SmokeFailure(f"` was not queued: {opened}")
        for attempt in range(6):
            ui = wait_inventory_ui(probe, guard, lambda ui: ui["open"] and ui["outstanding"] == 0 and
                                   tuple(ui["actor"]) == merc, timeout, "the merc's open panel")
            previous = (ui.get("receipt") or {}).get("command", 0)
            reply = probe.receive(probe.send("UNLOAD_INPUT", *merc, HAND, ui["inventory_revision"]),
                                  ("unload_input", "error"), deadline, guard)
            evidence.setdefault("replies", []).append(reply)
            if reply.get("kind") != "unload_input" or not reply.get("queued"):
                raise SmokeFailure(f"the Shift+right-click on the gun was not queued: {reply}")
            outcome = None
            answered_by = min(deadline, time.monotonic() + 30)
            while outcome is None and time.monotonic() < answered_by:
                receipt = _states(probes, deadline, guard)[owner].get("receipt") or {}
                if receipt.get("command", 0) > previous and receipt.get("status") in (APPLIED, *TERMINAL_REFUSALS):
                    outcome = receipt
                else:
                    time.sleep(0.2)
            if outcome is None:
                raise SmokeFailure("the Shift+right-click on the gun sent no unload: no receipt within 30 s")
            if outcome and outcome.get("status") == APPLIED:
                applied = outcome
                break
            if not outcome or outcome.get("status") != 2 or outcome.get("reason") != 12:
                raise SmokeFailure(f"the unload was refused: {outcome}")
            time.sleep(1.0)  # still settling: press again
        if not applied:
            raise SmokeFailure("the unload was never applied")
        place = None
        while time.monotonic() < deadline:
            states = _states(probes, deadline, guard)
            rounds = {_actor(state, merc)["primary"]["ammo_count"] for state in states}
            place = new_magazine(stored, magazines(states[owner], merc, before["ammo_item"]))
            if rounds == {0} and place:
                break
            time.sleep(0.2)
        else:
            raise SmokeFailure(f"both clients never showed the gun empty with the magazine placed: {rounds}, {place}")
        evidence["magazine"] = place
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: merc {merc[0]}:{merc[1]} unloaded its gun ({before['ammo_count']} rounds -> 0 on both clients); "
              f"the magazine is in its {place}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed unload failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "unload-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
