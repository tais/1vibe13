#!/usr/bin/env python3
"""Installed stop on an open decision (6.5): the pre-battle panel waits for the next evening.

Two clients win the starter battle (seeded) and send the squad towards Drassen.
At the first battle on the way both see stock's pre-battle panel, and the server
is stopped right there. It must save, resume with the same decision (the sector,
the mercs, the numbers and the working buttons of the panel, the time), and do
so a second time. Then a player answers it: --answer enter goes into the sector
and wins there (seeded), --answer retreat sends the squad back on the road.
Queued Screen input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_battle_resume import halt_clients, start_clients
from full_engine_coop_installed_campaign import (
    battle_panel, checkpoint_record, group_with_id, press_battle, require_applied, wait_shared, wait_ui,
)
from full_engine_coop_installed_drassen_leg import A9, BATTLE_DECISION, D13, Leg, STRATEGIC, travel_leg
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
RESTORED = "[dedicated] resumed with 1 arrival decision(s) the players still owe: kind=2;"
PREPARED = 2
STOPS = 2


class BattleAhead(Exception):
    """The trip met its first battle decision."""


class StoppingLeg(Leg):
    """A trip that ends at the first battle decision."""

    def enter_battle(self, arrival, follower):
        raise BattleAhead(arrival)


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--leg-seconds", type=float, default=1800)
    parser.add_argument("--answer", choices=("enter", "retreat"), default="enter")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900 or not 60 <= args.leg_seconds <= 7200:
        parser.error("timeout must be 1..900 seconds and the trip 60..7200")
    return args


def decision_of(snapshot):
    """What the players see of the decision, without what a new process numbers anew."""
    campaign = snapshot["campaign"][0]
    groups = snapshot["groups"][0]["groups"]
    return {"arrival": {key: value for key, value in campaign["arrival"].items() if key != "decision"},
            "world_seconds": campaign["world_seconds"],
            "groups": sorted([group["slot"], group["x"], group["y"], group["between"], len(group["members"])] for group in groups)}


def look(leg):
    """Both clients' shared decision and the pre-battle panel each of them draws."""
    snapshot = wait_shared(leg.probes, leg.guard, leg.timeout, lambda value:
                           value["campaign"][0]["phase"] == STRATEGIC and
                           value["campaign"][0]["arrival"]["kind"] == BATTLE_DECISION and
                           value["campaign"][0]["arrival"]["stage"] == PREPARED)
    deadline = time.monotonic() + leg.timeout
    panels = [battle_panel(probe, leg.guard, deadline, lambda value: True, "the battle") for probe in leg.probes]
    # "frames" only counts how often a client has drawn its panel so far.
    return snapshot, dict(decision_of(snapshot), panels=[{key: value for key, value in panel.items() if key != "frames"}
                                                         for panel in panels])


def stop_and_resume(supervisor, leg, fixture, client_exe, environment, stop):
    """The server is stopped on the open decision and started again; the new leg."""
    run, before = leg.run, checkpoint_record(leg.run / "server-state")
    supervisor.stop(leg.server, expected_exit=0, timeout_seconds=120)
    halt_clients(leg.clients)
    after = checkpoint_record(run / "server-state")
    if after["generation"] <= before["generation"] or after["save_header"]["world_loaded"]:
        raise SmokeFailure(f"the stop did not save the map with its decision: {before} {after}")
    port = free_loopback_port()
    server = supervisor.start(f"server-resumed-{stop}", server_command(fixture, run / "server-state", port, "resume"),
                              run / "server", dict(environment, JA2_COOP_ENTRY_TEST_MODE="resumed-victory"))
    wait_for_marker(server, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{port}", leg.timeout)
    wait_for_marker(server, RESTORED, leg.timeout)
    clients = start_clients(supervisor, client_exe, run, port, environment)
    wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER)], leg.timeout)
    resumed = StoppingLeg(server, clients, run, leg.timeout, leg.evidence)
    resumed.sequence = leg.sequence
    return resumed, after


def answer(leg, snapshot, choice):
    """A player answers the resumed decision on stock's panel."""
    arrival = snapshot["campaign"][0]["arrival"]
    leader = next(index for index, value in enumerate(snapshot["campaign"]) if value["local_leader"])
    if choice == "enter":
        Leg.enter_battle(leg, arrival, 1 - leader)
        return leg.win_here()
    deadline = time.monotonic() + leg.timeout
    ui = wait_ui(leg.probes[leader], deadline, leg.guard, lambda value: value["ready"] and value["enabled"] and
                 value["decision"] == arrival["decision"])
    earlier = (ui["action_result"] or {}).get("request_id", 0)
    pressed = press_battle(leg.probes[leader], ui, "retreat", deadline, leg.guard)
    done = wait_ui(leg.probes[leader], deadline, leg.guard, lambda value: not value["action_pending"] and
                   value["action_result"] is not None and value["action_result"]["request_id"] > earlier)
    require_applied(done["action_result"], pressed["ui"], done["action_result"]["action"], decision=arrival["decision"])
    squads = [[group["slot"], group["inc"]] for group in snapshot["groups"][0]["groups"]
              if [group["x"], group["y"]] == [arrival["x"], arrival["y"]]]
    gone = wait_shared(leg.probes, leg.guard, leg.timeout, lambda value: not value["campaign"][0]["arrival"]["decision"] and
                       all(group_with_id(value, squad)["between"] for squad in squads))
    return {"receipt": done["action_result"], "squads": [group_with_id(gone, squad) for squad in squads]}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the decision resume probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-decision-resume-"))
    print(f"Installed decision resume logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "stop_and_resume_on_a_prepared_battle", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False, "answer": args.answer,
                "looks": [], "checkpoints": []}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}",
                        args.timeout_seconds)
        clients = start_clients(supervisor, client_exe, run, port, environment)
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], args.timeout_seconds)
        leg = StoppingLeg(server, clients, run, args.timeout_seconds, evidence)
        leg.win_here()
        try:
            travel_leg(leg, args.leg_seconds, A9, D13)
            raise SmokeFailure("the squad reached Drassen without a battle")
        except BattleAhead:
            pass
        snapshot, seen = look(leg)
        evidence["looks"].append(seen)
        for stop in range(1, STOPS + 1):
            leg, saved = stop_and_resume(supervisor, leg, fixture, client_exe, environment, stop)
            evidence["checkpoints"].append(saved)
            snapshot, again = look(leg)
            evidence["looks"].append(again)
            if again != seen:
                changed = [key for key in seen if seen[key] != again[key]]
                raise SmokeFailure(f"the resumed decision is another one ({changed}): {seen} {again}")
            print(f"Stop {stop}: saved and resumed with the same battle in {seen['arrival']['x']},{seen['arrival']['y']}.", flush=True)
        evidence["answered"] = answer(leg, snapshot, args.answer)
        for client in leg.clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(leg.server, expected_exit=0, timeout_seconds=120)
        if "resumed with" in log_text(leg.server).split("co-op campaign resumed", 1)[1]:
            raise SmokeFailure("the decision was taken over after the players were let in")
        evidence["passed"] = True
        print(f"PASS: the server was stopped {STOPS} times on a prepared battle, resumed with the same one each time, and "
              f"the players then chose to {args.answer}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed decision resume failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "decision-resume-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
