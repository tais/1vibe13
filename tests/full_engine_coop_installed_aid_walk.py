#!/usr/bin/env python3
"""Installed first-aid walk-up: stock's aid click on a patient farther away.

Two clients join the untouched starter battle and wait for the player's turn.
The test host wounds a teammate through the stock damage path (gunfire, so it
bleeds) and gives one of the owner's mercs, standing at least a step away
from it, a first-aid kit (a seeded aid). The owner then plays stock's mouse:
the medic's face in the TEAM panel, a right-click on the floor for the kit's
cross, the red cross over the patient, a click (slice 10).

Stock walks the medic to its action tile beside the patient (HandleItem's
medkit branch: FindAdjacentGridEx, then the walk with MERC_GIVEAID pending)
and begins the aid there. In co-op the authority answers the click with that
walk; once the medic stands still beside the patient, the client sends the
click again and the aid begins. Both clients show the medic leave its tile,
stand on a straight neighbour of the patient and treat the patient.

Part B, stock's cursor and refusals: first the red cross over a healthy
teammate, whose click shows stock's own line ("%s doesn't need first aid.",
or the rest line for a merc below full life) in the message lane and as the
UI message, and sends nothing. Then, in the battle's turn-based combat, the
red cross over the patient carries stock's centred AP number, which is the
begin, the walk the medic then pays and a turn of one look or none (the
host reports the begin and the look).
Controller and mouse input through the test client, not physical OS input or
painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import time

from full_engine_coop_installed_battle_resume import prepare_run, start_new_battle, wait_for_player_turn
from full_engine_coop_installed_movement import _states, _actor
from full_engine_coop_installed_process_smoke import (
    ProcessSupervisor, SmokeFailure, log_text, process_environment, wait_for_marker,
)

ROOT = Path(__file__).resolve().parents[1]
SEEDED = re.compile(r"\[co-op entry test\] aid seeded: medic=(\d+):(\d+); patient=(\d+):(\d+); "
                    r"medic-grid=(-?\d+); patient-grid=(-?\d+); distance=(-?\d+); health=(-?\d+); "
                    r"bleeding=(-?\d+); kit=(\d+); begin=(-?\d+); look=(-?\d+)")
APPLIED, TERMINAL_REFUSALS = 3, (2, 4, 5)
PLAYER_TEAM = 0
# Stock's TacticalStr[CANNOT_NO_NEED_FIRST_AID_STR] and gzLateLocalizedString[19]
# (i18n/_EnglishText.cpp), each with the patient's name for %s.
NO_NEED_LINE = "%s doesn't need first aid."
REST_LINE = ("%s does not need immediate first aid or bandaging but rather more serious medical attention "
             "and/or rest.")
WHITE = 208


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


def cell(grid, columns):
    """(column, row) of a grid number."""
    return grid % columns, grid // columns


def beside(medic_grid, patient_grid, columns):
    """The medic stands where stock's first aid begins at once: a straight
    neighbour of the patient (FindAdjacentGridEx's four directions)."""
    (mx, my), (px, py) = cell(medic_grid, columns), cell(patient_grid, columns)
    return abs(mx - px) + abs(my - py) == 1


def steps_apart(first, second, columns):
    """How many king's steps apart two grids are."""
    (ax, ay), (bx, by) = cell(first, columns), cell(second, columns)
    return max(abs(ax - bx), abs(ay - by))


def choose_pair(state):
    """The owner's merc and a teammate it does not stand beside, both healthy
    enough to wound and on the same level, nearest first: (medic, patient)."""
    columns = state["columns"]
    owned = [tuple(actor) for actor in state["assigned"]]
    team = [actor for actor in state["actors"]
            if actor["team"] == PLAYER_TEAM and actor["active"] and actor["in_sector"] and not actor["hostile"]
            and actor["life"] >= 40]
    best = None
    for medic_id in owned:
        medic = next((actor for actor in team if (actor["slot"], actor["inc"]) == medic_id), None)
        if medic is None:
            continue
        for patient in team:
            patient_id = (patient["slot"], patient["inc"])
            if patient_id == medic_id or patient["level"] != medic["level"] or \
                    beside(medic["grid"], patient["grid"], columns):
                continue
            distance = steps_apart(medic["grid"], patient["grid"], columns)
            if best is None or distance < best[0]:
                best = (distance, medic_id, patient_id)
    return (best[1], best[2]) if best else None


def seeded(text, medic, patient):
    """The host's aid report for this pair, or None."""
    for match in SEEDED.finditer(text):
        values = [int(value) for value in match.groups()]
        if tuple(values[:2]) == tuple(medic) and tuple(values[2:4]) == tuple(patient):
            return {"medic_grid": values[4], "patient_grid": values[5], "distance": values[6],
                    "health": values[7], "bleeding": values[8], "kit": values[9], "begin": values[10],
                    "look": values[11]}
    return None


def choose_bystander(state, medic, patient):
    """Teammates a click with the kit refuses with stock's line: not the medic
    or the patient, on the medic's level, alive in the sector, not bleeding and
    at OKLIFE or more."""
    medic_actor = next(actor for actor in state["actors"] if (actor["slot"], actor["inc"]) == tuple(medic))
    return [(actor["slot"], actor["inc"]) for actor in state["actors"]
            if (actor["slot"], actor["inc"]) not in (tuple(medic), tuple(patient)) and actor["team"] == PLAYER_TEAM
            and actor["active"] and actor["in_sector"] and not actor["hostile"]
            and actor["level"] == medic_actor["level"] and actor["bleeding"] == 0 and actor["life"] >= 15]


def refusal_line(name, life, maximum):
    """Stock's line for a click on a teammate who doesn't bleed: no need at
    full life, rest below it (UIMouseOnValidAttackLocation's order)."""
    return (NO_NEED_LINE if life == maximum else REST_LINE).replace("%s", name, 1)


def aid_number_is_stock(number, walk, begin, look):
    """Stock's first-aid cursor number (DrawUIMovementPath): the begin, the
    walk and the turn to the patient, which is one look or none."""
    return number - walk - begin in {0, look}


def providing_to(actor, patient):
    service = actor.get("medical_service") or {}
    return bool(service.get("providing")) and \
        (service.get("patient_slot"), service.get("patient_inc")) == tuple(patient)


def aid_view(states, medic, patient):
    """(medic grid, patient grid, patient bleeding, kit points, treating) both
    clients show, or None while they differ."""
    views = set()
    for state in states:
        medic_actor, patient_actor = _actor(state, medic), _actor(state, patient)
        views.add((medic_actor["grid"], patient_actor["grid"], patient_actor["bleeding"],
                   medic_actor["hand_medical_kit_points"], providing_to(medic_actor, patient)))
    return views.pop() if len(views) == 1 else None


def frontmost_point(drawn, others):
    """A point on the drawn patient that the client's hover gives to it.
    Stock's FindSoldier, like the client, picks the frontmost body box under
    the mouse (its feet lowest on the screen), so a merc standing in front
    covers part of the patient. The box's centre when the patient is frontmost
    there, else the nearest point two pixels inside the box where it is, or
    None when the patient is covered everywhere."""
    from full_engine_coop_installed_hover import inside
    left, top, right, bottom = drawn["box"]
    foot = drawn["foot"][1]
    middle = ((left + right) // 2, (top + bottom) // 2)
    points = [middle] + sorted(((x, y) for x in range(left + 2, right - 2) for y in range(top + 2, bottom - 2)),
                               key=lambda point: (abs(point[0] - middle[0]) + abs(point[1] - middle[1]), point))
    for point in points:
        if inside(point, drawn["box"]) and all(
                not inside(point, other["box"]) or other["foot"][1] < foot for other in others):
            return point
    return None


def centred_ui_message(probe, guard, deadline, expected, width, within=5):
    """The box of stock's UI message showing `expected`, centred where stock
    puts it (in battle the MESSAGES reply carries it)."""
    from full_engine_coop_installed_bayonet import messages, ui_message_centred
    until = min(deadline, time.monotonic() + within)
    shown = None
    while time.monotonic() < until:
        shown = messages(probe, guard, deadline).get("ui_message")
        if ui_message_centred(shown, expected, width):
            return shown["box"]
        time.sleep(0.1)
    raise SmokeFailure(f"stock's UI message never showed {expected!r} centred: {shown}")


def ui_message_gone(probe, guard, deadline, within=10):
    """Seconds until stock's UI message is gone. A click while it shows only
    ends it, in turn-based combat as in real time (Turn Based Input.cpp's
    left click, EndUIMessage), so the probe waits as a player would."""
    from full_engine_coop_installed_bayonet import messages
    started = time.monotonic()
    until = min(deadline, started + within)
    while time.monotonic() < until:
        if not (messages(probe, guard, deadline).get("ui_message") or {}).get("shown"):
            return round(time.monotonic() - started, 2)
        time.sleep(0.1)
    raise SmokeFailure(f"stock's UI message was still up after {within} seconds")


def refuse_bystander(probe, guard, deadline, state, medic, patient, others):
    """Stock's red cross over a healthy teammate and a click: stock's own line
    in the message lane and as the UI message, and no command leaves."""
    from full_engine_coop_installed_cursor import AID_ACTIVE, click, cursor_reply, mouse_at, wait_cursor
    from full_engine_coop_installed_hover import actor_screen, hover, text
    from full_engine_coop_installed_map_edge import feedback_line, own_lines
    candidates = choose_bystander(state, medic, patient)
    for bystander in candidates:
        drawn = actor_screen(probe, guard, deadline, bystander)
        if drawn is None:
            continue
        point = frontmost_point(drawn, [other for key, other in others.items() if key != bystander])
        if point is None:
            continue
        mouse_at(probe, guard, deadline, *point)
        wait_cursor(probe, guard, deadline, AID_ACTIVE)
        label = hover(probe, guard, deadline)
        if tuple(label.get("actor") or ()) != bystander:
            continue
        expected = refusal_line(text(label["name"]), label["life"], label["max"])
        width = cursor_reply(probe, guard, deadline)["screen"][0]

        def count():
            return [seen for seen, _, _ in own_lines(probe, guard, deadline)].count(expected)
        lines_before = count()
        receipt = (_states([probe], deadline, guard)[0].get("receipt") or {}).get("command")
        click(probe, guard, deadline, *point, "LEFT")
        line = feedback_line(probe, guard, deadline, lambda seen: seen == expected)
        box = centred_ui_message(probe, guard, deadline, expected, width)
        time.sleep(1.0)
        after = (_states([probe], deadline, guard)[0].get("receipt") or {}).get("command")
        if after != receipt:
            raise SmokeFailure(f"a click on the healthy teammate {bystander} sent command {after}")
        shown = count() - lines_before
        if shown != 1:
            raise SmokeFailure(f"stock's refusal showed {shown} lines, not one: {own_lines(probe, guard, deadline)}")
        gone = ui_message_gone(probe, guard, deadline)
        return {"bystander": list(bystander), "point": list(point), "line": line, "ui_box": box,
                "ui_gone_after_s": gone}
    raise SmokeFailure(f"no healthy teammate of {candidates} could be pointed at alone")


def wait_aid_number(probe, guard, deadline, within=20):
    """The cursor's centred first-aid number once the client composed and drew it."""
    from full_engine_coop_installed_cursor import AID_ACTIVE, cursor_reply
    until = min(deadline, time.monotonic() + within)
    reply = {}
    while time.monotonic() < until:
        reply = cursor_reply(probe, guard, deadline)
        number = (reply.get("decoration") or {}).get("number") or {}
        if reply.get("cursor") == AID_ACTIVE and number.get("shown") and number.get("drawn"):
            if not number.get("centred") or (reply.get("decoration") or {}).get("bar", {}).get("shown"):
                raise SmokeFailure(f"stock's first-aid number is centred and has no bar: {reply}")
            return number
        time.sleep(0.1)
    raise SmokeFailure(f"the red cross over the patient never carried stock's AP number: {reply}")


def click_patient(probe, guard, deadline, state, medic, patient):
    """Stock's mouse: the medic's face, a right-click on the floor for the
    kit's cross, the red cross over a healthy teammate and a refused click,
    the red cross over the patient with its number, a click."""
    from full_engine_coop_installed_cursor import (
        AID, AID_ACTIVE, click, cursor_reply, mouse_at, wait_cursor, wait_selected,
    )
    from full_engine_coop_installed_grenade import floor_point
    from full_engine_coop_installed_hover import actor_screen
    portrait = probe.receive(probe.send("PORTRAIT_POINT", *medic), ("portrait_point", "error"), deadline, guard)
    if portrait.get("kind") != "portrait_point" or not portrait.get("found"):
        raise SmokeFailure(f"the TEAM panel does not show merc {medic}'s face: {portrait}")
    click(probe, guard, deadline, *portrait["point"], "LEFT")
    wait_selected(probe, guard, deadline, lambda selected: selected == tuple(medic))
    centred = probe.receive(probe.send("CENTER", _actor(state, patient)["grid"]), ("center", "error"),
                            deadline, guard)
    if centred.get("kind") != "center" or not centred.get("centred"):
        raise SmokeFailure(f"the owner could not look at the patient: {centred}")
    drawn, until = None, min(deadline, time.monotonic() + 10)
    while drawn is None and time.monotonic() < until:
        drawn = actor_screen(probe, guard, deadline, patient)
        if drawn is None:
            time.sleep(0.1)
    if drawn is None:
        raise SmokeFailure(f"the owner's view does not draw the patient {patient}")
    floor = floor_point(probe, guard, deadline, state, cursor_reply(probe, guard, deadline))
    drawn_all = {(actor["slot"], actor["inc"]): actor_screen(probe, guard, deadline, (actor["slot"], actor["inc"]))
                 for actor in state["actors"]}
    drawn_all = {key: value for key, value in drawn_all.items() if value}
    others = [other for key, other in drawn_all.items() if key != tuple(patient)]
    body = frontmost_point(drawn, others)
    if body is None:
        raise SmokeFailure(f"mercs in front cover all of the patient {patient}: {drawn['box']}, "
                           f"{[other['box'] for other in others]}")
    steps = []
    mouse_at(probe, guard, deadline, *floor)
    click(probe, guard, deadline, *floor, "RIGHT")
    steps.append(("right-click on the floor: the kit's cross", wait_cursor(probe, guard, deadline, AID)))
    refused = refuse_bystander(probe, guard, deadline, state, medic, patient, drawn_all)
    mouse_at(probe, guard, deadline, *body)
    steps.append(("over the patient: stock's red cross", wait_cursor(probe, guard, deadline, AID_ACTIVE)))
    number = wait_aid_number(probe, guard, deadline)
    points = _actor(_states([probe], deadline, guard)[0], medic)["ap"]
    if number["invalid"] or number["color"] != WHITE or number["value"] > points:
        raise SmokeFailure(f"the medic with {points} points sees the number {number}")
    click(probe, guard, deadline, *body, "LEFT")
    return {"floor": list(floor), "body": list(body), "steps": steps, "refused": refused,
            "number": number, "points_at_click": points}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the aid walk-up probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    run = prepare_run(installed, "ja2-coop-aid-walk-", ("server", "client-a", "client-b"))
    print(f"Installed aid walk-up logs: {run}", flush=True)
    evidence = {"qualification_scope": "starter_battle_aid_walk_up", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        server, clients, states = start_new_battle(supervisor, fixture, client_exe, run, environment, timeout)
        probes, guard, states = wait_for_player_turn(clients, server, timeout)
        deadline = time.monotonic() + timeout
        owner = 0
        pair = choose_pair(states[owner])
        if not pair:
            raise SmokeFailure("the owner has no merc that does not stand beside a healthy teammate")
        medic, patient = pair
        columns = states[owner]["columns"]
        evidence.update({"medic": list(medic), "patient": list(patient)})
        trigger = run / "server" / "aid-trigger.request"
        trigger.write_text(f"{medic[0]} {medic[1]} {patient[0]} {patient[1]}\n", encoding="ascii")
        trigger.rename(run / "server" / "aid-trigger.txt")
        wait_for_marker(server, "[co-op entry test] aid ", timeout)
        seed = seeded(log_text(server), medic, patient)
        evidence["seed"] = seed
        if not seed or seed["bleeding"] <= 0 or seed["kit"] == 0:
            raise SmokeFailure(f"the host did not seed a bleeding patient and a medic with a kit: {seed}")
        before = None
        while time.monotonic() < deadline:
            before = aid_view(_states(probes, deadline, guard), medic, patient)
            if before and before[2] > 0 and before[3] > 0 and not before[4]:
                break
            time.sleep(0.2)
        else:
            raise SmokeFailure(f"both clients never showed the bleeding patient and the medic's kit: {before}")
        if beside(before[0], before[1], columns):
            raise SmokeFailure(f"the medic already stands beside the patient: {before}")
        evidence["before"] = list(before)
        first_receipt = _states([probes[owner]], deadline, guard)[0].get("receipt") or {}
        evidence["mouse"] = click_patient(probes[owner], guard, deadline, _states([probes[owner]], deadline,
                                                                                   guard)[0], medic, patient)
        path, receipts, treating = [before[0]], [], None
        poses = []  # (grid, animation) as the owner saw the medic change
        # The medic's points the owner last saw before the aid began: the
        # walk is paid, the begin's kneel and kit come with its animations.
        untreated_points = evidence["mouse"]["points_at_click"]
        # The walk is a few tiles and the aid begins about a second after the
        # medic arrives. The wait ends well before the run's deadline, so a
        # failure names what both clients showed, not a request's timeout.
        until = min(deadline - 20, time.monotonic() + 90)
        while time.monotonic() < until:
            states = _states(probes, deadline, guard)
            seen_medic = _actor(states[owner], medic)
            if not poses or poses[-1] != (seen_medic["grid"], seen_medic["animation"]):
                poses.append((seen_medic["grid"], seen_medic["animation"]))
            receipt = states[owner].get("receipt") or {}
            if receipt and receipt.get("command") != first_receipt.get("command") and receipt not in receipts:
                receipts.append(receipt)
                if receipt.get("status") in TERMINAL_REFUSALS:
                    raise SmokeFailure(f"the aid click was refused: {receipts}")
            view = aid_view(states, medic, patient)
            if view and view[0] != path[-1]:
                path.append(view[0])
            if view and not view[4] and treating is None:
                untreated_points = seen_medic["ap"]
            if view and view[4] and treating is None:
                treating = list(view)
            # The aid's Applied receipt and the world update showing the
            # treatment travel apart; both are awaited.
            if treating is not None and len({receipt["command"] for receipt in receipts
                                             if receipt.get("status") == APPLIED}) >= 2:
                break
            time.sleep(0.1)
        evidence.update({"medic_path": path, "receipts": receipts, "medic_poses": poses})
        if treating is None:
            if len(path) > 1 and beside(path[-1], before[1], columns):
                raise SmokeFailure(f"the medic walked beside the patient but never began aid: path {path}, "
                                   f"receipts {receipts}")
            raise SmokeFailure(f"both clients never showed the medic walk over and treat the patient: path {path}, "
                               f"receipts {receipts}")
        if len(path) < 2:
            raise SmokeFailure(f"the medic began aid without walking: {path}")
        if not beside(treating[0], treating[1], columns):
            raise SmokeFailure(f"the medic treats from a tile that is no straight neighbour: {treating}")
        commands = sorted({receipt["command"] for receipt in receipts if receipt.get("status") == APPLIED})
        if len(commands) < 2:
            raise SmokeFailure(f"the walk and the aid were not two applied commands: {receipts}")
        evidence["treating"] = treating
        evidence["applied_commands"] = commands
        number = evidence["mouse"]["number"]["value"]
        walk = evidence["mouse"]["points_at_click"] - untreated_points
        evidence["aid_number"] = {"number": number, "walk": walk, "begin": seed["begin"], "look": seed["look"],
                                  "turn": number - walk - seed["begin"]}
        if not aid_number_is_stock(number, walk, seed["begin"], seed["look"]):
            raise SmokeFailure(f"the cursor's first-aid number {number} is not stock's: the walk {walk}, the "
                               f"begin {seed['begin']} and a turn of 0 or {seed['look']}")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        refused = evidence["mouse"]["refused"]
        print(f"PASS: a click on the healthy teammate {refused['bystander'][0]}:{refused['bystander'][1]} showed "
              f"stock's line {refused['line']!r} and sent nothing; the red cross over the patient carried stock's "
              f"number {number} (the walk {walk}, the begin {seed['begin']}, a turn of "
              f"{number - walk - seed['begin']}); "
              f"with the kit's red cross over the patient {patient[0]}:{patient[1]} on {before[1]}, "
              f"no straight neighbour of the medic {medic[0]}:{medic[1]} on {before[0]}, a click walked the "
              f"medic {' -> '.join(str(grid) for grid in path)} beside it (poses {poses}), the client sent the "
              f"aid on arrival (commands {commands[0]} and {commands[-1]} applied), and both clients show the "
              f"medic treating the patient (bleeding {treating[2]}, kit {treating[3]}).", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed aid walk-up failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "aid-walk-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
