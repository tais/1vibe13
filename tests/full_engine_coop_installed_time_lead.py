#!/usr/bin/env python3
"""Installed hand-over of the campaign time controls in stock's boxes on them (S5d).

Two clients win the starter battle (seeded) and return to the map.
1. The other player's click on stock's '>' shows stock's OK box saying who
   holds the time controls; its OK sends nothing.
2. The time leader's right click on stock's clock asks in stock's YES/NO box;
   YES moves the time controls to the other ready player (a new leadership
   revision), both clients agree on the new leader, and the new leader runs
   the clock.
3. The new leader's client quits. The remaining player's click on the speed
   text offers to take the time controls over; YES makes that player the
   leader again.
With --idle the leader starts the clock and then does nothing, with the game
open. A minute later the other player's click offers to take the time controls
over; YES does, and the clock stops.
Seeded victory only; queued Screen input, not physical OS input or painted
pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import (
    map_key, qualification_guard, query, validate_campaign, wait_ui,
)
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_contracts import press_run, ready_campaigns
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_map_time import middle
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
TRANSFER_TIME_LEAD = 17
# Stock's boxes on the time controls (S5d).
HELD = "The other player holds the time controls."
HAND_OVER = "Hand the time controls to the other player?"
TAKE_OVER = "The player holding the time controls is offline. Take them over?"
TAKE_OVER_IDLE = "The player holding the time controls has done nothing for a minute. Take them over?"
IDLE_SECONDS = 60       # CoopIdlePlayerGrace


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--idle", action="store_true", help="the leader stays and does nothing")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def leader_index(campaigns):
    leaders = [index for index, value in enumerate(campaigns) if value["local_leader"]]
    return leaders[0] if len(leaders) == 1 else None


def map_reply(probe, guard, deadline, predicate, what, within=20):
    """The client's MAP reply once `predicate` holds for it."""
    until = min(deadline, time.monotonic() + within)
    seen = None
    while time.monotonic() < until:
        seen = probe.receive(probe.send("MAP", 9, 1), ("map", "error"), deadline, guard)
        if seen.get("kind") != "map":
            raise SmokeFailure(f"the client refused MAP: {seen}")
        if predicate(seen):
            return seen
        time.sleep(0.1)
    raise SmokeFailure(f"the strategic map never showed {what}: {seen}")


def panel_point(probe, guard, deadline, control):
    """The middle of one of stock's time controls under the map, as last drawn."""
    shown = map_reply(probe, guard, deadline, lambda value: value["shown"] and value["panel"]["frames"] > 0,
                      "stock's panel under the map")
    return middle(shown["panel"][f"{control}_rect"])


def time_box(probe, guard, deadline, text, buttons):
    """Stock's box on the time controls, drawn in the box the assignment menu's question uses (the MAP reply's
    "assign" record), with `text` and `buttons` buttons."""
    return map_reply(probe, guard, deadline,
                     lambda value: value["assign"]["message_shown"] and value["assign"]["text"] == text and
                     value["assign"]["button_count"] == buttons, f"stock's box saying {text!r}")["assign"]


def no_time_box(probe, guard, deadline):
    map_reply(probe, guard, deadline, lambda value: not value["assign"]["message_shown"], "the box gone")


def campaign_of(probe, guard, deadline, predicate, what):
    """The client's ready campaign status once `predicate` holds for it."""
    while time.monotonic() < deadline:
        status = query(probe, "CAMPAIGN", "campaign", deadline, guard)
        if validate_campaign(status) and predicate(status):
            return status
        time.sleep(0.2)
    raise SmokeFailure(f"the client's campaign never showed {what}")


def answered(probe, guard, deadline, earlier, what):
    """The client's applied time-lead transfer after request `earlier`."""
    done = wait_ui(probe, deadline, guard, lambda v: not v["action_pending"] and v["action_result"] is not None and
                   v["action_result"]["request_id"] > earlier)
    receipt = done["action_result"]
    if receipt["action"] != TRANSFER_TIME_LEAD or receipt["outcome"] != 1:
        raise SmokeFailure(f"{what} was not applied: {receipt}")
    return receipt


def holder_box(probes, guard, timeout, evidence):
    """1. The other player's click on '>' shows who holds the time controls; OK sends nothing."""
    deadline = time.monotonic() + timeout
    before = ready_campaigns(probes, guard, deadline)
    leader = leader_index(before)
    if leader is None:
        raise SmokeFailure("exactly one client must hold the time controls")
    other = 1 - leader
    ui = wait_ui(probes[other], deadline, guard, lambda v: v["ready"] and v["enabled"] and not v["action_pending"])
    faster = panel_point(probes[other], guard, deadline, "faster")
    click(probes[other], guard, deadline, *faster, "LEFT")
    box = time_box(probes[other], guard, deadline, HELD, 1)
    click(probes[other], guard, deadline, *middle(box["button"]), "LEFT")
    no_time_box(probes[other], guard, deadline)
    time.sleep(1)
    after = query(probes[other], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
    now = ready_campaigns(probes, guard, deadline)
    if (after["action_pending"] or after["time_pending"] or after["action_result"] != ui["action_result"] or
            after["time_result"] != ui["time_result"] or now[0]["leader_revision"] != before[0]["leader_revision"] or
            now[0]["time_control_revision"] != before[0]["time_control_revision"]):
        raise SmokeFailure(f"the box saying who holds the time controls sent something: {after} {now[0]}")
    evidence["holder_box"] = {"player": other, "click": faster, "text": box["text"], "buttons": box["button_count"]}


def hand_over(probes, guard, timeout, evidence):
    """2. The leader's right click on the clock and YES; returns the index of the new leader."""
    deadline = time.monotonic() + timeout
    before = ready_campaigns(probes, guard, deadline)
    leader = leader_index(before)
    if leader is None:
        raise SmokeFailure("exactly one client must hold the time controls")
    ui = wait_ui(probes[leader], deadline, guard,
                 lambda v: v["ready"] and v["enabled"] and not v["time_lead_armed"] and not v["action_pending"])
    earlier = (ui["action_result"] or {}).get("request_id", 0)
    clock = panel_point(probes[leader], guard, deadline, "clock")
    click(probes[leader], guard, deadline, *clock, "RIGHT")
    box = time_box(probes[leader], guard, deadline, HAND_OVER, 2)
    wait_ui(probes[leader], deadline, guard, lambda v: v["ready"] and v["time_lead_armed"])
    click(probes[leader], guard, deadline, *middle(box["button"]), "LEFT")
    receipt = answered(probes[leader], guard, deadline, earlier, "the time-lead hand-over")
    while time.monotonic() < deadline:
        after = ready_campaigns(probes, guard, deadline)
        new = leader_index(after)
        if new is not None and new != leader and after[0]["leader"] == after[1]["leader"] and \
                after[0]["leader_revision"] > before[0]["leader_revision"]:
            evidence["handover"] = {"from": leader, "to": new, "clock_right_click": clock, "text": box["text"],
                                    "receipt": receipt,
                                    "leader_revision": [before[0]["leader_revision"], after[0]["leader_revision"]]}
            return new, after
        time.sleep(0.2)
    raise SmokeFailure("the clients never agreed on the new time leader")


def take_over(probe, guard, timeout, evidence):
    """3. With the leader offline, a click on the speed text and YES make this player the leader."""
    deadline = time.monotonic() + timeout
    before = campaign_of(probe, guard, deadline, lambda value: not value["leader_ready"] and not value["local_leader"],
                         "the time leader offline")
    ui = wait_ui(probe, deadline, guard, lambda v: v["ready"] and v["enabled"] and not v["action_pending"])
    earlier = (ui["action_result"] or {}).get("request_id", 0)
    speed = panel_point(probe, guard, deadline, "speed")
    click(probe, guard, deadline, *speed, "LEFT")
    box = time_box(probe, guard, deadline, TAKE_OVER, 2)
    click(probe, guard, deadline, *middle(box["button"]), "LEFT")
    receipt = answered(probe, guard, deadline, earlier, "the take-over")
    after = campaign_of(probe, guard, deadline, lambda value: value["local_leader"] and value["leader_ready"] and
                        value["leader_revision"] > before["leader_revision"], "this player leading time")
    evidence["take_over"] = {"click": speed, "text": box["text"], "receipt": receipt,
                             "leader_revision": [before["leader_revision"], after["leader_revision"]]}


def take_over_idle(probes, guard, timeout, evidence):
    """--idle: the leader does nothing for a minute; the other player's click and YES then make that player the leader."""
    deadline = time.monotonic() + timeout
    before = ready_campaigns(probes, guard, deadline)
    leader = leader_index(before)
    if leader is None or before[0].get("leader_idle"):
        raise SmokeFailure("exactly one client must hold the time controls, and not be idle yet")
    other, started = 1 - leader, time.monotonic()
    # The leader starts the clock at its slowest and walks away: the minute counts from there.
    time.sleep(10)
    map_key(probes[leader], guard, deadline, "PLUS")
    pressed = time.monotonic()
    campaign_of(probes[other], guard, deadline, lambda value: value["compression_active"], "the clock running")
    campaign_of(probes[other], guard, deadline, lambda value: value.get("leader_idle"), "the time leader idle")
    waited = time.monotonic() - pressed
    if not IDLE_SECONDS - 5 <= waited <= IDLE_SECONDS + 15:
        raise SmokeFailure(f"the leader was idle {waited:.0f} s after their last click")
    now = ready_campaigns(probes, guard, deadline)
    if not now[other]["leader_ready"] or now[other]["leader_revision"] != before[other]["leader_revision"]:
        raise SmokeFailure("the time controls changed hands by themselves")
    ui = wait_ui(probes[other], deadline, guard, lambda v: v["ready"] and v["enabled"] and not v["action_pending"])
    earlier = (ui["action_result"] or {}).get("request_id", 0)
    speed = panel_point(probes[other], guard, deadline, "speed")
    click(probes[other], guard, deadline, *speed, "LEFT")
    box = time_box(probes[other], guard, deadline, TAKE_OVER_IDLE, 2)
    click(probes[other], guard, deadline, *middle(box["button"]), "LEFT")
    receipt = answered(probes[other], guard, deadline, earlier, "the take-over")
    after = campaign_of(probes[other], guard, deadline, lambda value: value["local_leader"] and value["leader_ready"] and
                        value["leader_revision"] > before[other]["leader_revision"], "this player leading time")
    if after.get("leader_idle") or after["compression_active"]:
        raise SmokeFailure(f"the new leader counts as idle at once, or the clock runs on: {after}")
    campaign_of(probes[leader], guard, deadline, lambda value: not value["local_leader"], "the idle player without the time controls")
    evidence["take_over_idle"] = {"waited": round(waited), "from_start": round(pressed - started), "text": box["text"],
                                  "receipt": receipt}
    return round(waited)


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("time-lead probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-time-lead-"))
    print(f"Installed time-lead logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_native_victory_time_lead_handover", "seeded_native_fixture": True,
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
        evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)
        wait_count(server, CHECKPOINT_MARKER, 1, timeout)
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]

        holder_box(probes, guard, timeout, evidence)
        if args.idle:
            waited = take_over_idle(probes, guard, timeout, evidence)
            for client in clients:
                supervisor.stop(client, expected_exit=0, timeout_seconds=30)
            evidence["passed"] = True
            print(f"PASS: the leader started the clock and did nothing for {waited} s; the other player's click on the speed "
                  f"text then offered the time controls, and YES moved them and stopped the clock.", flush=True)
            return 0
        new, after = hand_over(probes, guard, timeout, evidence)
        start = after[0]["world_seconds"]
        press_run(probes[new], guard, 0, evidence)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            moving = ready_campaigns(probes, guard, deadline)
            if moving[0]["world_seconds"] > start:
                break
            time.sleep(0.3)
        else:
            raise SmokeFailure("the new time leader could not run the clock")
        if 1 not in evidence.get("run_outcomes", []):
            raise SmokeFailure(f"the new leader's run request was not applied: {evidence.get('run_outcomes')}")
        # 3. The new leader's client quits; the remaining player takes the time controls over.
        supervisor.stop(clients[new], expected_exit=0, timeout_seconds=30)
        remaining = 1 - new
        guard = qualification_guard(server, [clients[remaining]])
        take_over(probes[remaining], guard, timeout, evidence)
        supervisor.stop(clients[remaining], expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print("PASS: the other player's click on '>' showed who holds the time controls; the leader's right click "
              "on the clock and YES handed them over, both clients agreed on the new leader, who ran the clock; "
              "with that player gone, a click on the speed text and YES took them over.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed time-lead hand-over failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "time-lead-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
