#!/usr/bin/env python3
"""Installed dead line: a player's connection dies in a battle and neither end is told.

Two clients are in the untouched starter battle, each over a relay of its own. The
second player's connection then falls silent for good, as when a computer changes
networks: no error, no end, on either side. The other player's orders still count.

--return restart: the second player closes the game and starts it again at once,
while the server still takes the old connection for a living one.
--return wait: they leave it open. The game notices by itself that the server fell
silent, and connects again. Shortly before that the other player's orders still count.

Both times that player has their own mercs back in the same battle, and an order of
theirs is carried out. Queued controller input, not physical OS input or painted
pixels.
"""
import argparse
import json
import os
from pathlib import Path
import time

import full_engine_coop_installed_slow_link as slow_link
from full_engine_coop_installed_battle_resume import apply_one_move, prepare_run, start_new_battle
from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_process_smoke import (
    RECONNECTING_MARKER, TACTICAL_PRESENTATION_READY_MARKER, ProcessSupervisor, SmokeFailure, client_command, log_text,
    process_environment, wait_for_marker,
)
from full_engine_coop_installed_secured_stop import halt

ROOT = Path(__file__).resolve().parents[1]
RETURN_LIMIT = 200      # seconds: the game takes two minutes of silence for a lost connection
LATE_ORDER = 90         # seconds: by then everything meant for the silent player has piled up at the server


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--return", dest="way", choices=("restart", "wait"), required=True)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def owned(state):
    return sorted(tuple(actor) for actor in state["assigned"])


def move(probes, guard, states, player, timeout):
    """One order of that player alone, carried out by the server."""
    done = apply_one_move([probes[player]], guard, [states[player]], timeout)
    if not done:
        raise SmokeFailure(f"no order of player {player + 1} was carried out")
    return done


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    os.environ.setdefault(slow_link.VARIABLE, "delay=1")
    run = prepare_run(args.installed_data_root.resolve(strict=True), "ja2-coop-dead-line-",
                      ("server", "client-a", "client-b", "client-b-again"))
    print(f"Installed dead line logs: {run}", flush=True)
    evidence = {"qualification_scope": f"dead_connection_{args.way}", "seeded_native_fixture": False,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor, environment, timeout = ProcessSupervisor(), process_environment(), args.timeout_seconds
    try:
        server, clients, states = start_new_battle(supervisor, fixture, client_exe, run, environment, timeout)
        mercs = [owned(state) for state in states]
        evidence["mercs"], world = mercs, states[0]["world"]
        if any(len(one) != 2 for one in mercs) or set(mercs[0]) & set(mercs[1]):
            raise SmokeFailure(f"the players do not have two mercs each: {mercs}")
        slow_link.relays[1].die()
        died = time.monotonic()
        alone = qualification_guard(server, clients[:1], planned_reconnects=1)
        probe = _Probe(clients[0])
        evidence["other_player"] = move([probe], alone, _states([probe], time.monotonic() + timeout, alone), 0, timeout)
        print(f"The line is dead; the other player's order still counts: {evidence['other_player']}", flush=True)
        if args.way == "restart":
            halt(clients[1])
            clients[1] = supervisor.start("client-b-again", client_command(client_exe, run / "client-b-state",
                                          slow_link.relays[1].server_port), run / "client-b-again", environment, driven=True)
        else:
            time.sleep(max(0, died + LATE_ORDER - time.monotonic()))
            evidence["other_player_late"] = move([probe], alone, _states([probe], time.monotonic() + timeout, alone), 0, 25)
            print(f"{LATE_ORDER} s later they still count: {evidence['other_player_late']}", flush=True)
            wait_for_marker(clients[1], RECONNECTING_MARKER, RETURN_LIMIT)
            evidence["noticed_after_seconds"] = round(time.monotonic() - died)
            print(f"The game noticed after {evidence['noticed_after_seconds']} s.", flush=True)
        guard = qualification_guard(server, clients, planned_reconnects=2)
        if args.way == "restart":
            wait_for_marker(clients[1], TACTICAL_PRESENTATION_READY_MARKER, timeout)
        probes, deadline = [_Probe(client) for client in clients], died + RETURN_LIMIT + 60
        while True:
            states = _states(probes, deadline, guard)
            if (all(state["ready"] and state["world"] == world for state in states) and
                    [owned(state) for state in states] == mercs):
                break
            if time.monotonic() > deadline:
                raise SmokeFailure(f"the players' mercs did not come back: {[owned(state) for state in states]}")
            time.sleep(0.5)
        evidence["back_after_seconds"] = round(time.monotonic() - died)
        until = time.monotonic() + timeout
        # The other player's last step may have caused an interrupt: nobody orders until it is settled.
        while any(not state["in_combat"] or state["team"] != 0 or state["commands_blocked"] for state in states):
            if time.monotonic() > until:
                raise SmokeFailure("the players' turn did not come again")
            time.sleep(0.5)
            states = _states(probes, until, guard)
        evidence["returned_player"] = move(probes, guard, states, 1, timeout)
        if "[dedicated] co-op runtime failed:" in log_text(server):
            raise SmokeFailure("the server failed")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: the second player's connection died without a word; they {'started the game again' if args.way == 'restart' else 'waited'} "
              f"and had their mercs back {evidence['back_after_seconds']} s after that; both players' orders count.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed dead line failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "dead-line-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
