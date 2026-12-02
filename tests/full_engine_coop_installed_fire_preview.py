#!/usr/bin/env python3
"""Installed fire preview: the hit chance and AP cost of a shot before it is fired.

Two clients join the untouched starter battle and wait for the players' turn.
On client A the shipping tactical Screen aims the selected merc's gun (F) at a
seen enemy (Tab), as a player's keyboard would. The server answers a preview
for exactly that shot and the aim feedback line shows its chance to hit and
its action-point cost, the numbers stock's targeting cursor shows. One aim
click (- or +) asks again: the cost and the chance follow the aim. Enter fires
at that aim: the shot is applied and the merc spends exactly the previewed
points on both clients. Queued key input and the drawn feedback line, not
painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import time

from full_engine_coop_installed_battle_resume import prepare_run, start_new_battle, wait_for_player_turn
from full_engine_coop_installed_camera import press
from full_engine_coop_installed_movement import _actor, _states
from full_engine_coop_installed_process_smoke import ProcessSupervisor, SmokeFailure, process_environment

ROOT = Path(__file__).resolve().parents[1]
APPLIED, TERMINAL_REFUSALS = 3, (2, 4, 5)
SHOWN = re.compile(r"\| hit (\d+)% \| AP (-?\d+) of (-?\d+) \| Enter fire")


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


def aim_preview(probe, guard, deadline):
    reply = probe.receive(probe.send("AIM_PREVIEW"), ("aim_preview", "error"), deadline, guard)
    if reply.get("kind") != "aim_preview":
        raise SmokeFailure(f"the client did not report its aim: {reply}")
    return reply


def shown_numbers(text):
    """(chance, cost, available) from the drawn feedback line, or None."""
    match = SHOWN.search(text or "")
    return tuple(int(value) for value in match.groups()) if match else None


def wait_answered(probe, guard, deadline, aim=None, within=20):
    """Polls until the Screen aims at an actor (at `aim`, when given) and shows
    the server's answer for exactly that shot; returns the last reply."""
    until = min(deadline, time.monotonic() + within)
    reply = {}
    while time.monotonic() < until:
        reply = aim_preview(probe, guard, deadline)
        if (reply.get("aiming") and (aim is None or reply["aim"] == aim) and reply["preview"]["ready"] and
                shown_numbers(reply.get("text"))):
            return reply
        time.sleep(0.1)
    raise SmokeFailure(f"the aim feedback never showed the server's numbers for the shot: {reply}")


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
    evidence = {"qualification_scope": "starter_battle_aimed_shot_preview", "seeded_native_fixture": False,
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
        press(owner, guard, deadline, "F")
        press(owner, guard, deadline, "TAB")
        first = wait_answered(owner, guard, deadline)
        evidence["first"] = first
        answered = first
        if first["preview"]["max_aim"] >= 1:
            # One aim click toward the other end: the preview follows it, as
            # stock's cursor numbers do (more aim never costs fewer points or
            # lowers the chance).
            step, key = (-1, "MINUS") if first["aim"] > 0 else (1, "PLUS")
            press(owner, guard, deadline, key)
            answered = wait_answered(owner, guard, deadline, aim=first["aim"] + step)
            evidence["second"] = answered
            low, high = (answered, first) if step < 0 else (first, answered)
            if (high["preview"]["ap"] < low["preview"]["ap"] or
                    high["preview"]["chance"] < low["preview"]["chance"]):
                raise SmokeFailure(f"more aim cost fewer points or lowered the chance: {low} -> {high}")
        shooter, target = tuple(answered["shooter"]), tuple(answered["target"])
        preview = answered["preview"]
        chance, cost, available = shown_numbers(answered["text"])
        if (chance, cost, available) != (preview["chance"], preview["ap"], preview["available"]):
            raise SmokeFailure(f"the drawn line does not show the server's numbers: {answered}")
        if not preview["possible"] or cost <= 0 or not 0 <= chance <= 100:
            raise SmokeFailure(f"the server did not offer a shot to fire: {preview}")
        state = _states(probes, deadline, guard)
        before = _actor(state[0], shooter)["ap"]
        if available != before:
            raise SmokeFailure(f"the preview counts {available} points, the merc has {before}")
        previous = (state[0].get("receipt") or {}).get("command", 0)
        press(owner, guard, deadline, "ENTER")
        receipt = None
        while time.monotonic() < deadline and receipt is None:
            current = _states(probes, deadline, guard)[0].get("receipt") or {}
            if current.get("command", 0) > previous and current.get("status") in (APPLIED, *TERMINAL_REFUSALS):
                receipt = current
            else:
                time.sleep(0.1)
        evidence["receipt"] = receipt
        if not receipt or receipt.get("status") != APPLIED:
            raise SmokeFailure(f"Enter did not fire the previewed shot: {receipt}")
        after = settled_points(probes, guard, deadline, shooter, before)
        evidence["points"] = {"before": before, "previewed_cost": cost, "after": after}
        if after is None:
            raise SmokeFailure(f"the merc's points never settled below {before} on both clients after the shot")
        if after != before - cost:
            raise SmokeFailure(f"the shot cost {before - after} points, the preview said {cost}")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        aims = f"aim {first['aim']}: hit {first['preview']['chance']}%, {first['preview']['ap']} AP"
        if "second" in evidence:
            aims += f"; aim {answered['aim']}: hit {chance}%, {cost} AP"
        print(f"PASS: client A aimed merc {shooter[0]}:{shooter[1]} at {target[0]}:{target[1]} and its feedback "
              f"showed the server's preview ({aims}, of {available}); Enter fired at aim {answered['aim']} and "
              f"both clients show {before} -> {after} points.", flush=True)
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
