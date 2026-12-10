#!/usr/bin/env python3
"""Installed militia box: stock's militia box from the assignment menu (S2e).

Two clients win the starter battle (seeded) and return to the map. The test
host seeds Drassen as the Drassen militia probe does (B13-D13 player-held,
full loyalty, volunteers, the squad moved to D13, its first merc a leader)
and, for this probe, takes all leadership from the squad's second merc. It
also sends the leader's training order once without the player's yes to the
unpaid fee (parameter 0): the server refuses it (FeeNotAgreed) and charges
nothing. Stock's menu never sends an order its gates refuse, so the host also
sends the leaderless merc's training with the yes: the server's own stock
gate refuses it (Refused), again before charging.

On client A the second merc's Militia line opens stock's militia box beside
the main box, level with the Militia line, with stock's Train and Cancel.
Train is yellow (stock's basic check passes, the full one does not); its click
shows stock's leadership box naming the merc, whose OK leaves the box; Cancel
closes the militia box only and Esc the menu, all without a request. The
leader's Train is green: its click closes the menu and stock's question asks
about the sector's fee ("Training a squad of town militia will cost $N.
Approve expenditure?") with YES and NO; NO sends nothing. Asked again, YES
sends the training with the player's yes: the server charges exactly that fee
from the shared balance, and both lists show the leader on TRAIN_TOWN.
Seeded Drassen only; queued Screen input, not physical OS input or painted
pixels. --miss-yes is the negative control: the YES click lands just below its
button, which sends nothing, so the training never comes.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

import full_engine_coop_installed_assign_menu as menu
from full_engine_coop_installed_assignments import shared_balance
from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
SEEDED = re.compile(r"\[co-op entry test\] drassen seeded: group=(\d+); leader=(\d+):(\d+); loyalty=(\d+); "
                    r"volunteers=(-?\d+); balance=(-?\d+)")
BOX_SEEDED = re.compile(r"\[co-op entry test\] militia box seeded: leaderless=(\d+):(\d+); unagreed=(\d+); "
                        r"assignment=(-?\d+); charged=(-?\d+); fee=(-?\d+); refused=(\d+); "
                        r"refused_assignment=(-?\d+)")
# The model's messages, the co-op militia code and stock's TRAIN_TOWN, as the
# assignment menu probe has them.
MILITIA_LEADERSHIP, MILITIA_FEE, TRAIN_MILITIA = menu.MILITIA_LEADERSHIP, menu.MILITIA_FEE, menu.TRAIN_MILITIA
NATIVE_TRAIN_TOWN = menu.NATIVE[menu.TRAIN_MILITIA]
# The team record's militia reasons (CoopCampaignMilitiaRefusal).
REFUSED_LEADERSHIP = 4
# DedicatedCoopAssignmentCode::Refused and ::FeeNotAgreed.
REFUSED, FEE_NOT_AGREED = 6, 10


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--miss-yes", action="store_true",
                        help="negative control: click just below the question's YES button instead of on it")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def parse_seed(text):
    """The Drassen seed's leader and the militia box seed's leaderless merc and unagreed order."""
    drassen, box = SEEDED.search(text), BOX_SEEDED.search(text)
    if not drassen or not box:
        return None
    return {"leader": [int(drassen.group(2)), int(drassen.group(3))], "balance": int(drassen.group(6)),
            "leaderless": [int(box.group(1)), int(box.group(2))], "unagreed": int(box.group(3)),
            "assignment": int(box.group(4)), "charged": int(box.group(5)), "fee": int(box.group(6)),
            "refused": int(box.group(7)), "refused_assignment": int(box.group(8))}


def leadership_text(name):
    """Stock's New113HAMMessage[6] for the merc."""
    return f"{name} lacks sufficient Leadership score to train militia."


def fee_text(fee):
    """HandleInterfaceMessageForCostOfTrainingMilitia's question for one sector:
    pMilitiaConfirmStrings[0], the fee, pMilitiaConfirmStrings[1]."""
    return f"Training a squad of town militia will cost ${fee}. Approve expenditure?"


def yellow_train(probe, guard, timeout, actor):
    """The leaderless merc's yellow Train: stock's leadership box naming the
    merc, OK leaving the militia box, Cancel closing it only, Esc the menu."""
    _, middle, _, wait_map = menu._map()
    deadline = time.monotonic() + timeout
    earlier = menu.last_request(probe, guard, deadline)
    opened = menu.militia_box(probe, guard, deadline, actor, f"merc {actor}")
    second = opened["assign"]["boxes"][1]
    member = menu.member_of(opened["team"], actor)
    if not second["secondary"] & (1 << menu.MILITIA_TRAIN) or member["militia"][0] != REFUSED_LEADERSHIP:
        raise SmokeFailure(f"the leaderless merc's Train is not yellow for leadership: {second} {member['militia']}")
    click(probe, guard, deadline, *menu.lit(probe, guard, deadline, 1, menu.MILITIA_TRAIN, "the yellow Train"), "LEFT")
    boxed = wait_map(probe, guard, deadline, menu.A9, lambda v: v["assign"]["message"] == MILITIA_LEADERSHIP and
                     v["assign"]["message_shown"] and v["assign"]["second"] == menu.MILITIA, "stock's leadership box")
    if boxed["assign"]["text"] != leadership_text(member["name"]) or boxed["assign"]["button_count"] != 1:
        raise SmokeFailure(f"the leadership box is not stock's for {member['name']}: {boxed['assign']}")
    click(probe, guard, deadline, *middle(boxed["assign"]["button"]), "LEFT")
    wait_map(probe, guard, deadline, menu.A9, lambda v: v["assign"]["message"] == menu.NO_MESSAGE and
             not v["assign"]["message_shown"] and v["assign"]["second"] == menu.MILITIA, "OK leaving the militia box")
    click(probe, guard, deadline, *menu.lit(probe, guard, deadline, 1, menu.MILITIA_CANCEL, "the militia box's Cancel"),
          "LEFT")
    wait_map(probe, guard, deadline, menu.A9, lambda v: v["assign"]["first"] == menu.MAIN and
             v["assign"]["second"] == menu.NONE, "Cancel closing the militia box only")
    menu.close_with_escape(probe, guard, deadline, "Esc closing the menu")
    menu.no_request(probe, guard, deadline, earlier, "the yellow Train")
    return {"actor": actor, "box": second, "text": boxed["assign"]["text"], "rect": boxed["assign"]["message_rect"]}


def fee_question(probe, guard, deadline, actor, fee):
    """The leader's green Train: the menu closes and stock's question asks the fee."""
    _, _, _, wait_map = menu._map()
    opened = menu.militia_box(probe, guard, deadline, actor, f"merc {actor}")
    second = opened["assign"]["boxes"][1]
    member = menu.member_of(opened["team"], actor)
    if second["shaded"] & 1 or second["secondary"] & 1 or member["militia"] != [0, 0, fee]:
        raise SmokeFailure(f"the leader's Train is not green with the seeded fee {fee}: {second} {member['militia']}")
    click(probe, guard, deadline, *menu.lit(probe, guard, deadline, 1, menu.MILITIA_TRAIN, "the green Train"), "LEFT")
    asked = wait_map(probe, guard, deadline, menu.A9, lambda v: v["assign"]["message"] == MILITIA_FEE and
                     v["assign"]["message_shown"] and v["assign"]["first"] == menu.NONE and
                     v["assign"]["boxes"][0]["kind"] == menu.NONE, "stock's fee question with the menu closed")
    shown = asked["assign"]
    if shown["text"] != fee_text(fee) or shown["message_fee"] != fee or shown["button_count"] != 2:
        raise SmokeFailure(f"the question is not stock's YES/NO for ${fee}: {shown}")
    return asked


def answer_fee(probes, guard, timeout, actor, fee, balance, miss_yes):
    """NO sends nothing; asked again, YES sends the training with the player's
    yes, the server charges exactly the fee and both lists show TRAIN_TOWN."""
    _, middle, _, wait_map = menu._map()
    probe = probes[0]
    deadline = time.monotonic() + timeout
    earlier = menu.last_request(probe, guard, deadline)
    asked = fee_question(probe, guard, deadline, actor, fee)
    click(probe, guard, deadline, *middle(asked["assign"]["button_no"]), "LEFT")
    wait_map(probe, guard, deadline, menu.A9, lambda v: v["assign"]["message"] == menu.NO_MESSAGE and
             not v["assign"]["message_shown"] and v["assign"]["first"] == menu.NONE, "NO ending the question")
    menu.no_request(probe, guard, deadline, earlier, "the question's NO")
    asked = fee_question(probe, guard, deadline, actor, fee)
    yes = asked["assign"]["button"]
    spot = [yes[0] + yes[2] // 2, yes[1] + yes[3] + 3] if miss_yes else middle(yes)
    click(probe, guard, deadline, *spot, "LEFT")
    receipt = menu.receipt_after(probe, guard, deadline, earlier)
    if (receipt["action"] != menu.SET_ASSIGNMENT or receipt["decision"] != actor[0] | (actor[1] << 16) or
            receipt["destination"] != [TRAIN_MILITIA, 1] or receipt["outcome"] != menu.APPLIED):
        raise SmokeFailure(f"YES did not train merc {actor} with the player's yes: {receipt}")
    after = shared_balance(probes, guard, timeout, lambda value: value < balance)
    if balance - after != fee:
        raise SmokeFailure(f"the server charged ${balance - after}, not the question's ${fee}")
    menu.both_show(probes, guard, deadline, actor, NATIVE_TRAIN_TOWN, f"merc {actor} on TRAIN_TOWN")
    return {"actor": actor, "question": asked["assign"]["text"], "rect": asked["assign"]["message_rect"],
            "receipt": receipt, "balance": [balance, after]}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("militia box probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-militia-box-"))
    print(f"Installed militia box logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_drassen_militia_box", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_DRASSEN="1", JA2_COOP_ENTRY_MILITIA_BOX="1"))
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
        wait_count(server, menu.CHECKPOINT_MARKER, 1, timeout)
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]
        wait_for_marker(server, "[co-op entry test] militia box seeded", timeout)
        seed = parse_seed(log_text(server))
        evidence["seed"] = seed
        if not seed:
            raise SmokeFailure("the militia box fixture did not report its seed")
        # The server refused the leader's order without the player's yes to the fee, and the
        # leaderless merc's order with it (its own stock gate), both before charging anything.
        if (seed["unagreed"] != FEE_NOT_AGREED or seed["charged"] != 0 or seed["fee"] <= 0 or
                seed["assignment"] == NATIVE_TRAIN_TOWN):
            raise SmokeFailure(f"the server did not refuse the unagreed fee before charging it: {seed}")
        if seed["refused"] != REFUSED or seed["refused_assignment"] == NATIVE_TRAIN_TOWN:
            raise SmokeFailure(f"the server's stock gate did not refuse the leaderless merc's agreed order: {seed}")
        _, _, _, wait_map = menu._map()
        leader, leaderless = seed["leader"], seed["leaderless"]
        wait_map(probes[0], guard, time.monotonic() + timeout, menu.A9, lambda v: v["shown"] and v["team"]["shown"] and
                 all(actor in v["team"]["order"] for actor in (leader, leaderless)) and
                 menu.member_of(v["team"], leader)["militia"][2] == seed["fee"], "both mercs on the list with the fee")
        balance = shared_balance(probes, guard, timeout)
        # 1. The leaderless merc's yellow Train brings stock's leadership box.
        evidence["yellow"] = yellow_train(probes[0], guard, timeout, leaderless)
        # 2. The leader's green Train asks stock's question: NO sends nothing, YES trains and pays.
        evidence["fee"] = answer_fee(probes, guard, timeout, leader, seed["fee"], balance, args.miss_yes)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: in seeded Drassen the server refused the leader's training without a yes to the ${seed['fee']} "
              f"fee and the leaderless merc's with it (stock's gate), charging nothing; merc {leaderless}'s militia box showed Train yellow and stock's box "
              f"{evidence['yellow']['text']!r}, OK and Cancel left without a request; merc {leader}'s green Train "
              f"closed the menu and asked {evidence['fee']['question']!r}: NO sent nothing, YES trained the merc "
              f"(TRAIN_TOWN on both lists) and the shared balance paid exactly the fee "
              f"({evidence['fee']['balance'][0]} -> {evidence['fee']['balance'][1]}).", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed militia box failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "militia-box-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
