#!/usr/bin/env python3
"""Installed travel refusal: stock's own box says why a squad may not travel.

Two clients win the starter battle (seeded) and return to the map, where the
fixture leaves the squad's last merc unconscious, as after a battle that went
badly. A player picks the squad in stock's move box. Stock refuses at that
click, and that player's map shows stock's sentence with the merc's name ("...
is too injured to travel!") in stock's OK box; the other player sees no box, no
order went out, and OK closes the box. The player then does what
stock players do: the wounded merc becomes a patient (stock's assignment menu),
which takes the merc off the squad, and the same order is accepted. Seeded
victory and wound only; queued Screen input, not physical OS input or painted
pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

import full_engine_coop_installed_assign_menu as assign
from full_engine_coop_installed_campaign import (
    MoveRefused, close_move_box, group_with_id, map_view, paired_query, qualification_guard, query, require_applied,
    send_travel, wait_shared, wait_ui,
)
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_map_time import middle
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
HURT_MARKER = re.compile(r"\[co-op entry test\] hurt merc seeded: actor=(\d+):(\d+); life=(\d+); squad=(\d+)")
TRAVEL, NATIVE_REJECTED = 1, 6
# Multiplayer/CoopCampaignTravelRefusal.h: the detail's top bit, the squad
# member it is about, and stock's sentence (pMapErrorString).
REFUSAL_BIT, TOO_INJURED, TOO_TIRED = 0x8000, 33, 43
SQUADS = 40                             # assignments below this are stock's squads
INJURED_TEXT, TIRED_TEXT = "{} is too injured to travel!", "{} is too tired to travel."
A9, A10 = [9, 1], [10, 1]


class SquadTooTired(SmokeFailure):
    """Stock refuses the order because a merc is too tired to travel: the squad must sleep first."""

    def __init__(self, text, group):
        super().__init__(text)
        self.group = group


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


def refusal_of(receipt):
    """(stock's sentence, the squad member it is about) of a refused travel order, or None."""
    detail = receipt["native_detail"]
    if receipt["action"] != TRAVEL or receipt["outcome"] != NATIVE_REJECTED or not detail & REFUSAL_BIT:
        return None
    return detail & 0xFF, (detail >> 8) & 0x7F


def refused_merc(probes, guard, deadline, identity, member):
    """The merc's [slot, incarnation] at that place in the replicated squad."""
    squad = group_with_id({"groups": paired_query(probes, "GROUPS", "groups", deadline, guard)}, identity)
    if not 0 <= member < len(squad["members"]):
        raise SmokeFailure(f"the refusal is about member {member} of a squad of {len(squad['members'])}")
    return merc_of(squad["members"][member])


def merc_of(member):
    return [member["slot"], member["inc"]]


def map_assign(probe, guard, deadline, predicate, what):
    """The map's box record and team list (the MAP reply) once `predicate` holds."""
    _, _, _, wait_map = assign._map()
    return wait_map(probe, guard, deadline, A9, predicate, what)


def answer_refusal(probe, guard, deadline):
    """Stock's OK box on the refused order: its text, after a click on OK."""
    shown = map_assign(probe, guard, deadline, lambda v: v["assign"]["message_shown"] and
                       v["assign"]["button_count"] == 1, "stock's box on the refused order")
    click(probe, guard, deadline, *middle(shown["assign"]["button"]), "LEFT")
    map_assign(probe, guard, deadline, lambda v: not v["assign"]["message_shown"], "OK closing the box")
    return shown["assign"]["text"]


def refused_at_the_click(probe, guard, deadline, text):
    """(stock's sentence, the merc's [slot, incarnation]) behind the words of the move box's refusal, or None."""
    listed = map_assign(probe, guard, deadline, lambda v: v["shown"] and v["team"]["shown"], "the team list")
    for sentence, words in ((TOO_INJURED, INJURED_TEXT), (TOO_TIRED, TIRED_TEXT)):
        for member in listed["team"]["members"]:
            if text == words.format(member["name"]):
                return sentence, list(member["actor"])
    return None


def make_patient(probes, guard, timeout, index, actor):
    """Player `index` makes the merc a patient through stock's assignment menu, which takes them off the squad."""
    probe, deadline = probes[index], time.monotonic() + timeout
    earlier = assign.last_request(probe, guard, deadline)
    shown, _ = assign.open_menu(probe, guard, deadline, list(actor))
    if not assign.green(shown["assign"]["boxes"][0], assign.PATIENT_LINE):
        raise SmokeFailure(f"stock's menu does not offer merc {actor} the Patient line: {shown['assign']['boxes'][0]}")
    click(probe, guard, deadline, *assign.lit(probe, guard, deadline, 0, assign.PATIENT_LINE, "the Patient line"), "LEFT")
    receipt = assign.receipt_after(probe, guard, deadline, earlier)
    if receipt["action"] != assign.SET_ASSIGNMENT or receipt["outcome"] != assign.APPLIED or \
            receipt["decision"] != actor[0] | (actor[1] << 16) or receipt["destination"] != [assign.PATIENT, 0]:
        raise SmokeFailure(f"merc {actor} did not become a patient: {receipt}")
    assign.both_show(probes, guard, deadline, list(actor), assign.NATIVE[assign.PATIENT], f"merc {actor} as a patient")
    return receipt


def squad_in(groups, sector):
    """The squad standing in `sector`, not the patients or the dead who were left there."""
    for group in groups["groups"]:
        if [group["x"], group["y"]] == list(sector) and group["z"] == 0 and not group["between"] and \
                any(0 <= member["assignment"] < SQUADS for member in group["members"]):
            return [group["slot"], group["inc"]]
    raise SmokeFailure(f"nobody is left who can go on from {sector}: {groups['groups']}")


def travel_without_the_wounded(probes, guard, timeout, index, squad, target, left_behind):
    """Player `index` orders the squad in sector `squad` to `target`. A merc stock finds too injured to travel stays
    behind as a patient, and the squad is ordered again. Returns (group identity, the applied receipt); each merc
    left behind goes into `left_behind` with the box's text. Raises SquadTooTired when somebody must sleep first.
    After a rest the clock still runs while the order is plotted, so the order may bind a later revision."""
    while True:
        deadline = time.monotonic() + timeout
        ui = wait_ui(probes[index], deadline, guard, lambda value: value["ready"] and value["enabled"] and
                     value["selected"] != [0, 0] and not value["action_pending"] and value["decision"] == 0)
        identity = squad_in(paired_query(probes, "GROUPS", "groups", deadline, guard)[index], squad)
        try:
            _, before, done = send_travel(probes[index], ui, squad, target, deadline, guard, identity)
        except MoveRefused as refused:
            found = refused_at_the_click(probes[index], guard, deadline, refused.text)
            close_move_box(probes[index], squad, deadline, guard)
            if found is None or len(left_behind) >= 18:
                raise
            if found[0] == TOO_TIRED:
                raise SquadTooTired(refused.text, identity) from None
            print(f"Stock: {refused.text} The merc stays behind as a patient.", flush=True)
            make_patient(probes, guard, timeout, index, found[1])
            left_behind.append({"actor": found[1], "sector": list(squad), "text": refused.text})
            continue
        receipt = done["action_result"]
        refusal = refusal_of(receipt)
        if refusal is not None and refusal[0] == TOO_TIRED:
            raise SquadTooTired(answer_refusal(probes[index], guard, deadline), identity)
        if refusal is None or refusal[0] != TOO_INJURED or len(left_behind) >= 18:
            require_applied(receipt, before, TRAVEL, identity, list(target), clock_running=True)
            return identity, receipt
        actor = refused_merc(probes, guard, deadline, identity, refusal[1])
        text = answer_refusal(probes[index], guard, deadline)
        print(f"Stock: {text} The merc stays behind as a patient.", flush=True)
        make_patient(probes, guard, timeout, index, actor)
        left_behind.append({"actor": actor, "sector": list(squad), "text": text})


def refused_then_sent(probes, guard, server, timeout, evidence):
    """The refused order with its box, then the squad leaving without the wounded merc."""
    deadline = time.monotonic() + timeout
    while not (seeded := HURT_MARKER.search(log_text(server))):
        if time.monotonic() > deadline:
            raise SmokeFailure("the fixture never hurt a merc")
        time.sleep(0.2)
    hurt = [int(seeded.group(1)), int(seeded.group(2))]
    listed = map_assign(probes[0], guard, deadline, lambda v: v["shown"] and v["team"]["shown"] and
                        any(member["actor"] == hurt for member in v["team"]["members"]), "the list with the hurt merc")
    name = assign.member_of(listed["team"], hurt)["name"]
    ui = wait_ui(probes[0], deadline, guard, lambda value: value["ready"] and value["enabled"] and
                 value["selected"] != [0, 0] and not value["action_pending"] and value["decision"] == 0)
    identity = ui["selected"]
    try:
        _, _, done = send_travel(probes[0], ui, A9, A10, deadline, guard)
        raise SmokeFailure(f"stock's move box let the squad go with merc {hurt}: {done['action_result']}")
    except MoveRefused as refused:
        text = refused.text
    shown = map_view(probes[0], guard, deadline, A9, lambda v: v["route_box"]["message"], "stock's box")["route_box"]
    if text != INJURED_TEXT.format(name) or len(shown["buttons"]) != 1:
        raise SmokeFailure(f"the box is not stock's about {name}: {text!r}, {len(shown['buttons'])} button(s)")
    other = map_assign(probes[1], guard, deadline, lambda v: v["shown"], "the other player's map")
    if other["assign"]["message_shown"] or other["route_box"]["message"]:
        raise SmokeFailure(f"the other player got a box too: {other['assign']['text']!r}")
    squad = group_with_id({"groups": paired_query(probes, "GROUPS", "groups", deadline, guard)}, identity)
    if [squad["x"], squad["y"]] != A9 or squad["between"]:
        raise SmokeFailure(f"the refused squad moved: {squad}")
    close_move_box(probes[0], A9, deadline, guard)
    time.sleep(1)
    after = query(probes[0], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
    again = map_view(probes[0], guard, deadline, A9, lambda v: v["shown"], "the map after OK")["route_box"]
    if after["action_result"] != ui["action_result"] or after["action_pending"] or again["busy"]:
        raise SmokeFailure(f"the refused click sent something or the box came back: {after} {again}")
    evidence["refused"] = {"actor": hurt, "name": name, "text": text, "squad": squad}

    make_patient(probes, guard, timeout, 0, hurt)
    left_behind = []
    group, applied = travel_without_the_wounded(probes, guard, timeout, 0, A9, A10, left_behind)
    if left_behind or group != identity:
        raise SmokeFailure(f"the healthy squad was not the one sent, or was refused again: {group} {left_behind}")
    sent = wait_shared(probes, guard, timeout, lambda value: [group_with_id(value, identity)[key]
                       for key in ("destination_x", "destination_y")] == A10)
    travelling = group_with_id(sent, identity)
    if hurt in [merc_of(member) for member in travelling["members"]] or not travelling["members"]:
        raise SmokeFailure(f"the squad left with the wounded merc: {travelling}")
    evidence["sent"] = {"receipt": applied, "squad": travelling}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("travel refusal probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-travel-refusal-"))
    print(f"Installed travel refusal logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_native_victory_travel_refusal", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_HURT_MERC="1"))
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
        refused_then_sent(probes, guard, server, timeout, evidence)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: stock's box said {evidence['refused']['text']!r} to the player who gave the order and to nobody "
              "else; OK sent nothing; with that merc a patient the same squad was sent on its way.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed travel refusal failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "travel-refusal-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
