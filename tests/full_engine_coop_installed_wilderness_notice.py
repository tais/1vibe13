#!/usr/bin/env python3
"""Installed wilderness notice through stock's box (S4c).

Two clients win the starter battle (seeded) and return to the map; the test
host clears B9 and C9 of enemies and puts an NPC nobody has spoken to in each
(Gabby in B9, Madame in C9). The non-leader orders the squad from A9 to C9
(stock's mouse plot) and the leader runs the clock:

1. In B9, on the way, both clients show stock's "Squad 1 has noticed someone
   in sector B9" box with Continue and Stop. Esc leaves it standing, as in
   stock; the non-leader clicks Continue and the squad walks on.
2. In C9, where the route ends, the box shows OK alone; the leader answers
   with Enter, as stock's message box takes it.
3. The non-leader orders the squad back to A9; in B9 the box asks again and
   the non-leader clicks Stop. As in stock, B9 becomes the sector selected
   on that player's map, and the squad stays in B9 with no route while the
   clock runs on.

Seeded fixture; queued Screen input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import (
    answer_notice, apply_time, group_with_id, notice_box, order_travel, qualification_guard, query, require_applied,
    scoped_input, wait_shared, wait_ui,
)
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_map_travel import map_state, wait_map
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
SEEDED_MARKER = "[co-op entry test] wilderness NPCs seeded"
SEEDED = re.compile(r"\[co-op entry test\] wilderness NPCs seeded: B9 noticed=(\d); C9 noticed=(\d)")
TIME_SIXTY_MINUTES = 4
ACKNOWLEDGE, STOP = 2, 3
WILDERNESS, PENDING = 1, 1
ENTER, ESC = 7, 8
A9, B9, C9 = [9, 1], [9, 2], [9, 3]
# Long enough for the squad to walk from B9 to A9 had Stop not ended the route.
STAY_SECONDS = 3 * 3600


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


def notice_at(sector, end, previous=0):
    """A shared-snapshot predicate: the front decision is a newer pending
    wilderness notice in `sector`. Any other decision fails the run."""
    def predicate(snapshot):
        arrival = snapshot["campaign"][0]["arrival"]
        if not arrival["decision"] or arrival["decision"] <= previous:
            return False
        if (arrival["kind"] != WILDERNESS or arrival["stage"] != PENDING or [arrival["x"], arrival["y"]] != sector or
                arrival["final_destination"] != end):
            raise SmokeFailure(f"the squad met another arrival decision than the {sector} notice: {arrival}")
        return True
    return predicate


def answer_with_click(probe, decision, button, sector, end, action, deadline, guard):
    """One player's click on the notice's button, and the server's Applied
    receipt for it."""
    ui = wait_ui(probe, deadline, guard, lambda value: value["ready"] and value["enabled"] and value["decision"] == decision)
    before = (ui["action_result"] or {}).get("request_id", 0)
    clicked = answer_notice(probe, ui, button, sector, end, deadline, guard)
    answered = wait_ui(probe, deadline, guard,
                       lambda value: not value["action_pending"] and value["action_result"] is not None and
                       value["action_result"]["request_id"] > before)
    require_applied(answered["action_result"], clicked["ui"], action, decision=decision)
    return {"button": button, "point": clicked["point"], "receipt": answered["action_result"]}


def box_evidence(boxes):
    """What both clients drew: the same stock text and buttons."""
    if any((box["text"], box["label"], box["label_no"]) != (boxes[0]["text"], boxes[0]["label"], boxes[0]["label_no"])
           for box in boxes):
        raise SmokeFailure(f"the two clients drew different notices: {[box['text'] for box in boxes]}")
    return {"text": boxes[0]["text"], "squad": boxes[0]["squad"], "labels": [boxes[0]["label"], boxes[0]["label_no"]],
            "rect": boxes[0]["message_rect"]}


def run_clock(probe, deadline, guard):
    """The leader runs the clock once the answered notice has left the view."""
    wait_ui(probe, deadline, guard, lambda value: value["ready"] and value["enabled"] and not value["decision"])
    presses, _ = apply_time(probe, TIME_SIXTY_MINUTES, deadline, guard)
    return presses


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("wilderness notice probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-wilderness-notice-"))
    print(f"Installed wilderness notice logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_wilderness_npc_notice", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_CLEAR_ROUTE="1", JA2_COOP_ENTRY_WILDERNESS_NPC="1"))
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
        evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)
        wait_count(server, CHECKPOINT_MARKER, 1, timeout)
        wait_for_marker(server, SEEDED_MARKER, timeout)
        seeded = SEEDED.search(log_text(server))
        if not seeded or seeded.groups() != ("1", "1"):
            raise SmokeFailure(f"stock's wilderness rule does not stop for the seeded NPCs: {seeded and seeded.group(0)}")
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]

        initial = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2)
        leader = next(index for index, value in enumerate(initial["campaign"]) if value["local_leader"])
        follower = 1 - leader
        deadline = time.monotonic() + timeout
        selected = wait_ui(probes[follower], deadline, guard,
                           lambda value: value["ready"] and value["enabled"] and value["selected"] != [0, 0])
        identity = selected["selected"]
        plot, _ = order_travel(probes[follower], selected, A9, C9, deadline, guard)
        evidence["outward_plot"] = plot
        evidence["outward_clock"] = run_clock(probes[leader], deadline, guard)

        # 1. B9, on the way: Continue and Stop on both clients; Esc leaves it.
        snapshot = wait_shared(probes, guard, timeout, notice_at(B9, False))
        first = snapshot["campaign"][0]["arrival"]
        deadline = time.monotonic() + timeout
        evidence["b9_box"] = box_evidence([notice_box(probe, guard, deadline, "B9", False) for probe in probes])
        print(f"Squad reached B9 on the way; both clients show stock's notice: {evidence['b9_box']['text']!r} "
              f"{evidence['b9_box']['labels']}", flush=True)
        ui = wait_ui(probes[follower], deadline, guard,
                     lambda value: value["ready"] and value["enabled"] and value["decision"] == first["decision"])
        before = (ui["action_result"] or {}).get("request_id", 0)
        scoped_input(probes[follower], ui, ESC, deadline, guard)
        time.sleep(1.0)
        escaped = query(probes[follower], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
        if (escaped["decision"] != first["decision"] or escaped["action_pending"] or
                (escaped["action_result"] or {}).get("request_id", 0) != before):
            raise SmokeFailure(f"Esc answered stock's Continue/Stop box, which ignores it: {escaped}")
        notice_box(probes[follower], guard, deadline, "B9", False)
        evidence["escape_ignored"] = True
        evidence["continue"] = answer_with_click(probes[follower], first["decision"], "button", "B9", False,
                                                 ACKNOWLEDGE, deadline, guard)
        walking = wait_shared(probes, guard, timeout,
                              lambda snapshot: not snapshot["campaign"][0]["arrival"]["decision"] and
                              group_with_id(snapshot, identity)["between"])
        group = group_with_id(walking, identity)
        if [group["x"], group["y"]] != B9 or [group["next_x"], group["next_y"]] != C9:
            raise SmokeFailure(f"Continue did not send the squad on from B9 toward C9: {group}")
        evidence["continued"] = {key: group[key] for key in ("x", "y", "next_x", "next_y", "destination_x", "destination_y")}
        evidence["onward_clock"] = run_clock(probes[leader], deadline, guard)

        # 2. C9, where the route ends: OK alone; the leader answers with Enter.
        snapshot = wait_shared(probes, guard, timeout, notice_at(C9, True, first["decision"]))
        second = snapshot["campaign"][0]["arrival"]
        deadline = time.monotonic() + timeout
        evidence["c9_box"] = box_evidence([notice_box(probe, guard, deadline, "C9", True) for probe in probes])
        ui = wait_ui(probes[leader], deadline, guard,
                     lambda value: value["ready"] and value["enabled"] and value["decision"] == second["decision"])
        before = (ui["action_result"] or {}).get("request_id", 0)
        scoped_input(probes[leader], ui, ENTER, deadline, guard)
        answered = wait_ui(probes[leader], deadline, guard,
                           lambda value: not value["action_pending"] and value["action_result"] is not None and
                           value["action_result"]["request_id"] > before)
        require_applied(answered["action_result"], ui, ACKNOWLEDGE, decision=second["decision"])
        evidence["ok_receipt"] = answered["action_result"]
        arrived = wait_shared(probes, guard, timeout, lambda snapshot: not snapshot["campaign"][0]["arrival"]["decision"])
        group = group_with_id(arrived, identity)
        if group["between"] or [group["x"], group["y"]] != C9:
            raise SmokeFailure(f"OK did not leave the squad in C9: {group}")
        print("Squad reached C9 at the route's end; the leader's Enter answered stock's OK box.", flush=True)

        # 3. Back toward A9: the notice asks again in B9 and the non-leader stops there.
        ui = wait_ui(probes[follower], deadline, guard,
                     lambda value: value["ready"] and value["enabled"] and not value["decision"] and value["selected"] == identity)
        plot, _ = order_travel(probes[follower], ui, C9, A9, deadline, guard)
        evidence["return_plot"] = plot
        evidence["return_clock"] = run_clock(probes[leader], deadline, guard)
        snapshot = wait_shared(probes, guard, timeout, notice_at(B9, False, second["decision"]))
        third = snapshot["campaign"][0]["arrival"]
        deadline = time.monotonic() + timeout
        before = map_state(probes[follower], guard, deadline, B9)["team"]["selected_sector"]
        if before == B9 + [0]:
            raise SmokeFailure("B9 was already selected on the non-leader's map before Stop")
        evidence["stop"] = answer_with_click(probes[follower], third["decision"], "button_no", "B9", False, STOP,
                                             deadline, guard)
        # Stock's Stop selects the sector the squad stopped in (ChangeSelectedMapSector).
        selected = wait_map(probes[follower], guard, deadline, B9,
                            lambda value: value["shown"] and value["team"]["shown"] and
                            value["team"]["selected_sector"] == B9 + [0], "stock's Stop selecting B9")
        evidence["stop_selected"] = {"before": before, "after": selected["team"]["selected_sector"]}
        stopped = wait_shared(probes, guard, timeout, lambda snapshot: not snapshot["campaign"][0]["arrival"]["decision"])
        group = group_with_id(stopped, identity)
        if group["between"] or [group["x"], group["y"]] != B9 or group["destination_x"] or group["destination_y"]:
            raise SmokeFailure(f"Stop did not end the route in B9: {group}")
        start = stopped["campaign"][0]["world_seconds"]
        evidence["stay_clock"] = run_clock(probes[leader], deadline, guard)

        def stayed(snapshot):
            if snapshot["campaign"][0]["arrival"]["decision"]:
                raise SmokeFailure(f"an arrival decision came while the squad stood in B9: {snapshot['campaign'][0]['arrival']}")
            return snapshot["campaign"][0]["world_seconds"] >= start + STAY_SECONDS
        later = wait_shared(probes, guard, timeout, stayed)
        group = group_with_id(later, identity)
        if group["between"] or [group["x"], group["y"]] != B9:
            raise SmokeFailure(f"the stopped squad left B9: {group}")
        evidence["stayed"] = {"from": start, "to": later["campaign"][0]["world_seconds"]}
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: stock's notice box ({evidence['b9_box']['text']!r}) stopped the squad's route in B9 on both "
              f"clients; Esc left it, Continue walked on to C9, the OK box there took Enter, and Stop on the way back "
              f"selected B9 and kept the squad there for {STAY_SECONDS // 3600} hours.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed wilderness notice failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "wilderness-notice-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
