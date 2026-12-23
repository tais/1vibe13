#!/usr/bin/env python3
"""Installed talk panels their player leaves standing.

Two clients win the starter battle (seeded) and stay in A9. Client A talks to
Fatima and answers nothing: client B cannot use the panel at first, and after
a minute only its Done works, which closes the panel for both. Client A talks
to her again and is killed: once A's mercs are lent to client B, B goes on
with the talk. Fatima answers a second Friendly and ends the talk herself, as
in stock; otherwise B's Done closes it.

Before CoopConversationUseFor nobody but A could ever close either panel, and
an open panel holds the whole game: an older build of both executables is the
negative control.

Seeded victory only; queued Screen input, not physical OS input or painted
pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_npc_dialogue import (
    FATIMA, MAXIMUM_STALE_RETRIES, answer, command_outcome, conversations, find_actor, last_command, panel_control,
    quote_text, talk_click, talk_to_npc, wait_conversations,
)
from full_engine_coop_installed_offline_lend import LENT_MARKER
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
ANSWER_SECONDS = 60
FRIENDLY, LEAVE = 1, 0


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=240)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def offers(record):
    """What the drawn panel lets this player click: "nothing", "done" (only leaving), "answer" (rows too), or None."""
    panel = record.get("panel") or {}
    if not panel.get("shown"):
        return None
    if not panel_control(panel, LEAVE)["enabled"]:
        return "nothing"
    return "answer" if panel_control(panel, FRIENDLY)["enabled"] else "done"


def open_panel(probes, guard, npc, timeout):
    """Client A's click on the NPC beside its merc; both clients show the spoken panel."""
    for _ in range(MAXIMUM_STALE_RETRIES):
        previous = last_command(conversations([probes[0]], guard, time.monotonic() + timeout)[0])
        talk_click(probes[0], guard, npc, timeout)
        if command_outcome(probes[0], guard, previous, lambda r: r["conversation"] != 0, timeout) == "done":
            break
        time.sleep(0.3)
    else:
        raise SmokeFailure("talk stayed stale through every retry")
    return wait_conversations(probes, guard, lambda r: r[0]["conversation"] != 0 and not r[0]["speaking"], timeout,
                              "the opened panel")


def wait_offer(probe, guard, conversation, wanted, timeout):
    """Seconds until the player's panel offers `wanted`; every offer seen on the way."""
    start, seen = time.monotonic(), []
    while time.monotonic() < start + timeout:
        record = conversations([probe], guard, time.monotonic() + timeout)[0]
        if record.get("conversation") != conversation:
            raise SmokeFailure(f"the panel closed by itself while waiting for {wanted}: {seen}")
        offer = offers(record)
        if not seen or seen[-1] != offer:
            seen.append(offer)
        if offer == wanted:
            return round(time.monotonic() - start, 1), seen
        time.sleep(0.25)
    raise SmokeFailure(f"the other player's panel never offered {wanted} within {timeout:.0f} s: {seen}")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the abandoned talk probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-talk-abandoned-"))
    print(f"Installed abandoned talk logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "talk_panel_left_standing_by_its_player", "seeded_native_fixture": True,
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
        # The usual talk first: walk to her, one answer, Done.
        talk_to_npc(probes, guard, server, FATIMA, timeout, evidence)
        fatima = lambda: find_actor(_states(probes, time.monotonic() + timeout, guard)[0],
                                    lambda a: a["profile"] == FATIMA and a["life"] > 0)

        # 1. Client A opens a talk and does nothing.
        opened = open_panel(probes, guard, fatima(), timeout)
        first = opened[0]["conversation"]
        began = [offers(record) for record in conversations(probes, guard, time.monotonic() + timeout)]
        if began != ["answer", "nothing"]:
            raise SmokeFailure(f"at first only client A may use the panel: {began}")
        waited, seen = wait_offer(probes[1], guard, first, "done", ANSWER_SECONDS + 20)
        evidence["idle"] = {"seconds": waited, "offers": seen}
        if waited < ANSWER_SECONDS - 10 or "answer" in seen:
            raise SmokeFailure(f"client B's Done came too early, or it could speak for A's merc: {evidence['idle']}")
        answer(probes[1], guard, first, LEAVE, timeout)
        wait_conversations(probes, guard, lambda r: r[0]["conversation"] == 0, timeout, "the panel client B closed")
        print(f"Client A did nothing; client B's Done worked after {waited:.0f} seconds and closed the panel.", flush=True)

        # 2. Client A opens another one and is gone.
        opened = open_panel(probes, guard, fatima(), timeout)
        second, greeting = opened[0]["conversation"], quote_text(opened[0])
        if second == first:
            raise SmokeFailure("the second talk kept the first one's number")
        ProcessSupervisor._request_stop(clients[0], True)
        clients[0].process.wait(timeout=30)
        clients[0].close_log()
        guard = qualification_guard(server, [clients[1]], planned_reconnects=1)
        alone = [_Probe(clients[1])]
        waited, seen = wait_offer(alone[0], guard, second, "answer", ANSWER_SECONDS + 30)
        evidence["gone"] = {"seconds": waited, "offers": seen}
        wait_for_marker(server, LENT_MARKER, 10)
        answer(alone[0], guard, second, FRIENDLY, timeout)
        spoken = wait_conversations(alone, guard, lambda r: r[0]["conversation"] == second and
                                    quote_text(r[0]) not in ("", greeting), timeout, "her answer to client B")
        evidence["gone"]["said"] = [greeting, quote_text(spoken[0])]
        after = wait_conversations(alone, guard, lambda r: r[0]["conversation"] == 0 or not r[0]["speaking"], timeout,
                                   "the end of her line")
        evidence["gone"]["closed_by"] = "client B" if after[0]["conversation"] else "Fatima"
        answer(alone[0], guard, second, LEAVE, timeout)
        wait_conversations(alone, guard, lambda r: r[0]["conversation"] == 0, timeout, "the closed panel")
        supervisor.stop(clients[1], expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: with client A idle, client B could only close the panel, after {evidence['idle']['seconds']:.0f} seconds; "
              f"with client A gone, client B got the talk with A's merc after {waited:.0f} seconds and an answer; {evidence['gone']['closed_by']} closed it.",
              flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed abandoned talk failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "talk-abandoned-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
