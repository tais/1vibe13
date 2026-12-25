#!/usr/bin/env python3
"""Installed assignment menu: stock's assignment boxes on the team list (S2c).

Two clients win the starter battle (seeded) and return to the map. On client
A the merc's Assignment cell glows under the mouse; a click opens stock's
assignment box beside the list at the merc's row (the cell's glow goes out
under it), with stock's lines and the server's shading: a gray line neither
lights nor acts. Train opens stock's training box beside it, level with the
Train line, which stays lit; Practice opens the attribute box; a trainable
stat sends the self-training order, and both clients' lists show the merc
training. The map's squad boxes follow, as stock's ShowTeamAndVehicles draws
them (F2): before the order only stock's yellow on-duty boxes, after it one
yellow box fewer and stock's dull yellow box for the practising merc, on both
clients. A right click on the main box closes its submenus and Esc closes
the menu, a click off the boxes closes it too, all without a request. A line
stock shows yellow (a doctor or repairer without a kit) brings stock's OK box
with the merc's name; OK, or stock's o key, leaves the menu. Doctor, Patient
and Repair > Items assign whoever the server's checks offer them to. The lines
of the server's own menu (the shared book): Train > Teammates opens stock's
second box of stats, whose Cancel closes only it; Move items lists sectors; and
Exploration sends one merc exploring, on both lists. The time
leader's run key sends nothing while the menu shows. On Duty opens stock's
squad box beside the main box (S2d), with stock's squad lines and headcounts
and the server's CanCharacterSquad shading: a merc's own squad closes the
menu without a request, a squad stock refuses brings its OK box, and a squad
the merc can join sends the order (both lists show the merc on it, and the
box lists one squad more once the merc fills the empty last one). Militia
opens stock's militia box beside the main box at the Militia line (S2e),
Train and Cancel in stock's texts: Omerta has no militia-training facility in
the 1.13 data, so Train is gray (stock's basic check fails) and neither
lights nor acts, and Cancel closes the militia box only. Last,
client B dismisses the first merc on client A's list while A's menu is open
for the last one: the box moves up with its merc's row. Seeded victory only;
queued Screen input,
not physical OS input or painted pixels. --miss-line is the negative
control: the stat click lands just below the attribute box, which closes the
menu without a request.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

import full_engine_coop_installed_contracts as contracts
from full_engine_coop_installed_campaign import map_key, paired_query, qualification_guard, query, scoped_input, wait_ui
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
# CAMPAIGN_INPUT keys.
KEY_ESC, KEY_O = 8, 17
SET_ASSIGNMENT = 14
APPLIED, NATIVE_REJECTED = 1, 6
# The model's boxes and messages (FullEngineCoopClientMapAssign::Box, ::Message).
NONE, MAIN, EPC, REMOVE, TRAINING, REPAIR_BOX, ATTRIBUTE, SQUAD, MILITIA = range(9)
NO_MESSAGE, ON_THE_MOVE, NO_MED_KIT, NO_REPAIR_KIT = range(4)
SQUAD_MOVING, SQUAD_VEHICLE, SQUAD_TOO_FAR, SQUAD_FULL, SQUAD_CANNOT = range(4, 9)
MILITIA_ENEMIES, MILITIA_NO_VOLUNTEERS, MILITIA_NO_GUNS, MILITIA_LEADERSHIP, MILITIA_LOYALTY, MILITIA_FULL, \
    MILITIA_TRAINERS, MILITIA_FEE, MILITIA_CANT_AFFORD = range(9, 18)
# The team record's squad results (CoopCampaignSquadJoin: CanCharacterSquad + 7).
NOT_LISTED, ALREADY_IN, JOIN_SQUAD_MOVING, JOIN_MOVING, JOIN_VEHICLE, JOIN_TOO_FAR, JOIN_FULL, JOIN_CANNOT, \
    JOIN_CAN = range(9)
# SquadMenuBtnCallback's box for a squad the merc can't join.
JOIN_MESSAGE = {JOIN_SQUAD_MOVING: SQUAD_MOVING, JOIN_VEHICLE: SQUAD_VEHICLE, JOIN_TOO_FAR: SQUAD_TOO_FAR,
                JOIN_FULL: SQUAD_FULL, JOIN_MOVING: SQUAD_CANNOT, JOIN_CANNOT: SQUAD_CANNOT}
SQUADS = 40
# Stock's ASSIGN_MENU_* lines, TRAIN_MENU_* lines and the client's repair box.
ON_DUTY_LINE, DOCTOR_LINE, PATIENT_LINE, VEHICLE_LINE, REPAIR_LINE, TRAIN_LINE, MILITIA_LINE, CANCEL_LINE = \
    0, 1, 3, 4, 5, 8, 9, 16
MAIN_LINES = 17
PRACTICE, TRAINING_CANCEL, TRAINING_LINES = 0, 4, 5
ITEMS, REPAIR_CANCEL = 0, 1
# The militia box (S2e): stock's szMilitiaText[MILITIA_MENU_TRAIN] and [MILITIA_MENU_CANCEL].
MILITIA_TRAIN, MILITIA_CANCEL = 0, 1
MILITIA_LINES = ["Train new militia", "Cancel"]
STATS = 9  # stock's trainable stats, HEALTH..MEDICAL; then Cancel
# The team record's assignMenu bits (CoopCampaignAssignMenu).
ON_DUTY_BIT, DOCTOR_BIT, DOCTOR_NO_KIT_BIT, PATIENT_BIT = 1, 2, 4, 8
REPAIR_BIT, REPAIR_NO_KIT_BIT, REPAIR_ITEMS_BIT, PRACTISE_BIT = 16, 32, 64, 128
TRAIN_MILITIA_BIT, TRAIN_MILITIA_BASIC_BIT = 256, 512
GREEN, YELLOW, GRAY = range(3)
# The main box's lines the team record shades; the others follow the server's
# menu for the merc (Multiplayer/CoopAssignments.h), as do the training box's
# workers, teammates and trained-by-another lines.
TEAM_LINES = (ON_DUTY_LINE, DOCTOR_LINE, PATIENT_LINE, VEHICLE_LINE, TRAIN_LINE, MILITIA_LINE, CANCEL_LINE)
# The co-op assignment codes the menu sends, and the native assignments they set.
SQUAD_KIND, DOCTOR, PATIENT, REPAIR, TRAIN_SELF, TRAIN_MILITIA = 1, 2, 3, 4, 5, 6
NATIVE = {DOCTOR: 41, PATIENT: 42, REPAIR: 45, TRAIN_SELF: 47, TRAIN_MILITIA: 48}
NATIVE_ON_DUTY, NATIVE_VEHICLE = 40, 43
STRENGTH = 3
A9 = [9, 1]
# The lines and boxes of the server's menu (Multiplayer/CoopAssignments.h).
MOVE_ITEMS_LINE, EXPLORATION_LINE = 10, 14
TEAMMATES = 2
MOVE_ITEMS_BOX = 13
NATIVE_EXPLORATION = 82


def _map():
    """The map probes' helpers, imported late (they import the campaign probes)."""
    import full_engine_coop_installed_map_team as team
    import full_engine_coop_installed_map_time as clock
    import full_engine_coop_installed_map_travel as travel
    return team, clock.middle, travel.mouse_at, travel.wait_map


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--miss-line", action="store_true",
                        help="negative control: click just below the attribute box instead of the stat's line")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def main_shade(menu, line, listed=True):
    """HandleShadingOfLinesForAssignmentMenus over the server's checks (On Duty
    also needs squads to list); lines the client cannot assign yet are gray."""
    if line == ON_DUTY_LINE:
        return GREEN if menu & ON_DUTY_BIT and listed else GRAY
    if line == DOCTOR_LINE:
        return GREEN if menu & DOCTOR_BIT else YELLOW if menu & DOCTOR_NO_KIT_BIT else GRAY
    if line == PATIENT_LINE:
        return GREEN if menu & PATIENT_BIT else GRAY
    if line == REPAIR_LINE:
        return GREEN if menu & REPAIR_BIT else YELLOW if menu & REPAIR_NO_KIT_BIT else GRAY
    if line == TRAIN_LINE:
        return GREEN if menu & PRACTISE_BIT else GRAY
    if line == MILITIA_LINE:  # stock's "very basic check", CanCharacterOnDuty (S2e)
        return GREEN if menu & ON_DUTY_BIT else GRAY
    return GREEN if line == CANCEL_LINE else GRAY


def shading(shades):
    """(shaded, secondary) bit masks of a box's line shades."""
    shaded = sum(1 << line for line, shade in enumerate(shades) if shade == GRAY)
    secondary = sum(1 << line for line, shade in enumerate(shades) if shade == YELLOW)
    return shaded, secondary


def same_shades(box, expected, lines):
    """Whether these lines of a drawn box have the expected (shaded, secondary) bits."""
    mask = sum(1 << line for line in lines)
    return (box["shaded"] & mask, box["secondary"] & mask) == tuple(bits & mask for bits in expected)


def main_shading(menu, listed=True):
    return shading([main_shade(menu, line, listed) for line in range(MAIN_LINES)])


def training_shading(menu):
    return shading([GREEN if menu & PRACTISE_BIT else GRAY, GRAY, GRAY, GRAY, GREEN])


def attribute_shading(trainable):
    return shading([GREEN if trainable & (1 << stat) else GRAY for stat in range(STATS)] + [GREEN])


def repair_shading(menu):
    return shading([GREEN if menu & REPAIR_ITEMS_BIT else GRAY, GREEN])


def militia_shading(menu):
    """HandleShadingOfLinesForMilitiaMenu: Train green when the merc can train
    now, yellow on the basic check alone, else gray; Cancel green."""
    train = GREEN if menu & TRAIN_MILITIA_BIT else YELLOW if menu & TRAIN_MILITIA_BASIC_BIT else GRAY
    return shading([train, GREEN])


def militia_box(probe, guard, deadline, actor, what):
    """Open the merc's menu and click its green Militia line: stock's militia
    box beside the main box, level with the Militia line (DetermineBoxPositions),
    Militia lit, Train and Cancel in stock's texts, shaded by the server's checks."""
    _, _, _, wait_map = _map()
    shown, _ = open_menu(probe, guard, deadline, actor)
    box = shown["assign"]["boxes"][0]
    if box["shaded"] & (1 << MILITIA_LINE) or box["secondary"] & (1 << MILITIA_LINE):
        raise SmokeFailure(f"{what}: the Militia line is not green: {box} {member_of(shown['team'], actor)}")
    click(probe, guard, deadline, *lit(probe, guard, deadline, 0, MILITIA_LINE, f"{what}: the Militia line"), "LEFT")
    opened = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["second"] == MILITIA and
                      v["assign"]["boxes"][1]["kind"] == MILITIA, f"{what}: stock's militia box")
    first, second = opened["assign"]["boxes"][0], opened["assign"]["boxes"][1]
    if (second["rect"][0] != first["rect"][0] + first["rect"][2] or
            second["rect"][1] != first["rect"][1] + first["line_height"] * MILITIA_LINE or
            first["highlight"] != MILITIA_LINE):
        raise SmokeFailure(f"{what}: the militia box is not beside the main box at the Militia line, or Militia is "
                           f"not lit: {first} {second}")
    if second["lines"] != MILITIA_LINES:
        raise SmokeFailure(f"{what}: the militia box's lines are not stock's: {second['lines']}")
    menu = member_of(opened["team"], actor)["assign_menu"]
    if (second["shaded"], second["secondary"]) != militia_shading(menu):
        raise SmokeFailure(f"{what}: the militia box's shading is not the server's: {second} {menu}")
    return opened


def militia_gray(probes, guard, timeout):
    """Militia > a gray Train (Omerta trains no militia in the 1.13 data):
    it neither lights nor acts; Cancel closes the militia box only."""
    _, _, mouse_at, wait_map = _map()
    probe = probes[0]
    deadline = time.monotonic() + timeout
    value = wait_map(probe, guard, deadline, A9, lambda v: v["shown"] and v["team"]["shown"], "the list")
    listed = value["team"]
    rows = listed["order"][listed["first"]:listed["first"] + min(listed["count"], listed["shown_rows"])]
    able = [actor for actor in rows if member_of(listed, actor)["assign_menu"] & ON_DUTY_BIT and
            not member_of(listed, actor)["assign_menu"] & TRAIN_MILITIA_BASIC_BIT]
    if not able:
        raise SmokeFailure(f"no merc in Omerta may go on duty with stock's basic militia check failing: "
                           f"{listed['members']}")
    actor = able[0]
    earlier = last_request(probe, guard, deadline)
    opened = militia_box(probe, guard, deadline, actor, f"merc {actor}")
    second = opened["assign"]["boxes"][1]
    if not second["shaded"] & (1 << MILITIA_TRAIN):
        raise SmokeFailure(f"Train is not gray for merc {actor} in Omerta: {second}")
    mouse_at(probe, guard, deadline, line_spot(second, MILITIA_TRAIN))
    hovered = frames_under_mouse(probe, guard, deadline, "frames over the gray Train")
    if hovered["assign"]["boxes"][1]["highlight"] != -1:
        raise SmokeFailure(f"the gray Train lit under the mouse: {hovered['assign']['boxes'][1]}")
    click(probe, guard, deadline, *line_spot(second, MILITIA_TRAIN), "LEFT")
    clicked = frames_under_mouse(probe, guard, deadline, "frames after the gray Train's click")
    if clicked["assign"]["message"] != NO_MESSAGE or clicked["assign"]["second"] != MILITIA:
        raise SmokeFailure(f"the gray Train acted: {clicked['assign']}")
    click(probe, guard, deadline, *lit(probe, guard, deadline, 1, MILITIA_CANCEL, "the militia box's Cancel"), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == MAIN and v["assign"]["second"] == NONE and
             v["assign"]["boxes"][1]["kind"] == NONE, "Cancel closing the militia box only")
    close_with_escape(probe, guard, deadline, "Esc closing the menu")
    no_request(probe, guard, deadline, earlier, "the gray Train and Cancel")
    return {"actor": actor, "box": second, "assign_menu": member_of(opened["team"], actor)["assign_menu"]}


def green(box, line):
    return not (box["shaded"] | box["secondary"]) & (1 << line)


def order_by_menu(probe, guard, timeout, actor, kind):
    """One order through stock's assignment menu, as a player gives it (the
    other probes' way since S2f retired the O key): Repair > Items, or
    Militia > Train, answering stock's fee question YES when the sector is
    unpaid. Returns the order's receipt, or None when stock's menu does not
    offer the order (its line or Train is not green): then Esc closes the
    menu and nothing is sent."""
    _, middle, _, wait_map = _map()
    line, box, target = {REPAIR: (REPAIR_LINE, REPAIR_BOX, ITEMS),
                         TRAIN_MILITIA: (MILITIA_LINE, MILITIA, MILITIA_TRAIN)}[kind]
    deadline = time.monotonic() + timeout
    earlier = last_request(probe, guard, deadline)
    shown, _ = open_menu(probe, guard, deadline, actor)
    if not green(shown["assign"]["boxes"][0], line):
        close_with_escape(probe, guard, deadline, "Esc closing a menu that does not offer the order")
        no_request(probe, guard, deadline, earlier, "a menu without the order")
        return None
    click(probe, guard, deadline, *lit(probe, guard, deadline, 0, line, f"merc {actor}'s line {line}"), "LEFT")
    opened = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["second"] == box and
                      v["assign"]["boxes"][1]["kind"] == box, f"merc {actor}'s box {box}")
    if kind == REPAIR:  # vehicles, a SAM site and the robot stand above Items
        target = len(opened["assign"]["boxes"][1]["lines"]) - 2
    if not green(opened["assign"]["boxes"][1], target):
        close_with_escape(probe, guard, deadline, "Esc closing a box that does not offer the order")
        no_request(probe, guard, deadline, earlier, "a box without the order")
        return None
    fee = member_of(opened["team"], actor).get("militia", [0, 0, 0])[2] if kind == TRAIN_MILITIA else 0
    click(probe, guard, deadline, *lit(probe, guard, deadline, 1, target, f"merc {actor}'s order line"), "LEFT")
    if fee:
        asked = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["message"] == MILITIA_FEE and
                         v["assign"]["message_shown"], f"stock's fee question for merc {actor}")
        click(probe, guard, deadline, *middle(asked["assign"]["button"]), "LEFT")
    return receipt_after(probe, guard, deadline, earlier)


def squad_joins(member):
    """The squads the squad box lists for the merc: the server's leading results."""
    joins = member.get("squad_join", [])
    listed = next((at for at, join in enumerate(joins) if join == NOT_LISTED), len(joins))
    return joins[:listed]


def squad_shading(joins):
    """HandleShadingOfLinesForSquadMenu: a squad the merc can join green, one
    stock can't explain gray, the rest yellow; Cancel green."""
    return shading([GREEN if join == JOIN_CAN else GRAY if join == JOIN_CANNOT else YELLOW for join in joins] + [GREEN])


def on_duty_suffix(assignment):
    """CreateAssignmentsBox's On Duty line names the squad of a merc on one."""
    return f"({assignment + 1})" if 0 <= assignment < NATIVE_ON_DUTY else None


def yellow_line(member):
    """A main-box line stock shows yellow for this merc, and the message it brings (None: none)."""
    for line, message in ((DOCTOR_LINE, NO_MED_KIT), (REPAIR_LINE, NO_REPAIR_KIT)):
        if main_shade(member["assign_menu"], line) == YELLOW:
            return line, message
    return None


def line_spot(box, line):
    """The middle of a drawn box's line."""
    return [box["rect"][0] + box["rect"][2] // 2, box["line_top"] + box["line_height"] * line + box["line_height"] // 2]


def member_of(team, actor):
    return next(member for member in team["members"] if member["actor"] == actor)


def listed_row(probe, guard, deadline, actor, what):
    """The map with the list and no menu open, and the merc's shown row."""
    _, _, _, wait_map = _map()
    value = wait_map(probe, guard, deadline, A9, lambda v: v["shown"] and v["team"]["shown"] and
                     v["contract"]["state"] == 0 and v["assign"]["first"] == NONE and
                     v["assign"]["message"] == NO_MESSAGE and actor in v["team"]["order"], what)
    team = value["team"]
    row = team["order"].index(actor) - team["first"]
    if not 0 <= row < min(team["count"], team["shown_rows"]):
        raise SmokeFailure(f"merc {actor} is not on the list's shown rows: {team}")
    return value, row


def last_request(probe, guard, deadline):
    ui = wait_ui(probe, deadline, guard, lambda v: v["ready"] and not v["action_pending"])
    return (ui["action_result"] or {}).get("request_id", 0)


def no_request(probe, guard, deadline, earlier, what):
    """Nothing went out: no receipt newer than `earlier` and none pending."""
    time.sleep(2.5)
    after = wait_ui(probe, deadline, guard, lambda v: v["ready"])
    if after["action_pending"] or (after["action_result"] or {}).get("request_id", 0) != earlier:
        raise SmokeFailure(f"{what} sent an assignment request: {after['action_result']}")


def receipt_after(probe, guard, deadline, earlier):
    done = wait_ui(probe, deadline, guard, lambda v: not v["action_pending"] and v["action_result"] is not None and
                   v["action_result"]["request_id"] > earlier)
    return done["action_result"]


def frames_under_mouse(probe, guard, deadline, what):
    """The map five frames after the mouse moved (MOUSE_AT returns once the
    client has the new place)."""
    _, _, _, wait_map = _map()
    now = wait_map(probe, guard, deadline, A9, lambda v: True, what)["assign"]["frames"]
    return wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["frames"] > now + 5, what)


def lit(probe, guard, deadline, column, line, what):
    """Hover a drawn box's line and wait until it lights."""
    _, _, mouse_at, wait_map = _map()
    value = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["boxes"][column]["kind"] != NONE, what)
    spot = line_spot(value["assign"]["boxes"][column], line)
    mouse_at(probe, guard, deadline, spot)
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["boxes"][column]["highlight"] == line,
             f"{what}: line {line} lit under the mouse")
    return spot


def open_menu(probe, guard, deadline, actor):
    """Hover the merc's Assignment cell (it glows), click it: stock's first box
    for the merc beside the list at its row, the merc selected, no cell glowing."""
    team, middle, mouse_at, wait_map = _map()
    value, row = listed_row(probe, guard, deadline, actor, f"merc {actor} in the list")
    spot = middle(team.cell(value["team"], team.ASSIGNMENT_CELL, row))
    mouse_at(probe, guard, deadline, spot)
    glowing = wait_map(probe, guard, deadline, A9, lambda v: v["team"]["assign_line"] == v["team"]["first"] + row and
                       v["team"]["rows"][row]["assign_glow"] and 0 <= v["team"]["drawn_assign_glow"] <= 10,
                       f"merc {actor}'s assignment cell glowing under the mouse")
    click(probe, guard, deadline, *spot, "LEFT")
    shown = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] != NONE and
                     v["assign"]["merc"] == actor and v["assign"]["boxes"][0]["kind"] == v["assign"]["first"] and
                     not any(line["assign_glow"] for line in v["team"]["rows"]) and
                     v["team"]["order"][v["team"]["selected_row"]] == actor,
                     f"stock's assignment box for merc {actor}")
    cell = team.cell(shown["team"], team.ASSIGNMENT_CELL, row)
    box = shown["assign"]["boxes"][0]
    if box["rect"][0] != shown["team"]["region"][0] + 120 or box["rect"][1] != cell[1]:
        raise SmokeFailure(f"the box is not beside the list at the merc's row: {box['rect']} {cell} "
                           f"{shown['team']['region']}")
    return shown, glowing["team"]["drawn_assign_glow"]


def close_with_escape(probe, guard, deadline, what):
    _, _, _, wait_map = _map()
    ui = wait_ui(probe, deadline, guard, lambda v: v["ready"])
    scoped_input(probe, ui, KEY_ESC, deadline, guard)
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == NONE and
             v["assign"]["boxes"][0]["kind"] == NONE, what)


def both_show(probes, guard, deadline, actor, native, what):
    _, _, _, wait_map = _map()
    for other in probes:
        wait_map(other, guard, deadline, A9, lambda v: v["team"]["shown"] and
                 member_of(v["team"], actor)["assignment"] == native, f"{what} on both lists")


def train_by_menu(probes, guard, timeout, actor, miss_line):
    """Train > Practice > a trainable stat through stock's boxes; a gray line on
    the way neither lights nor acts."""
    team, middle, mouse_at, wait_map = _map()
    probe = probes[0]
    deadline = time.monotonic() + timeout
    earlier = last_request(probe, guard, deadline)
    shown, glow = open_menu(probe, guard, deadline, actor)
    member = member_of(shown["team"], actor)
    box = shown["assign"]["boxes"][0]
    seen = {"actor": actor, "assign_menu": member["assign_menu"], "trainable": member["trainable"], "glow": glow,
            "main": box}
    if shown["assign"]["first"] != MAIN or len(box["lines"]) != MAIN_LINES or not box["lines"][CANCEL_LINE]:
        raise SmokeFailure(f"merc {actor} did not get stock's assignment box: {shown['assign']}")
    if not same_shades(box, main_shading(member["assign_menu"], bool(squad_joins(member))), TEAM_LINES):
        raise SmokeFailure(f"the box's shading is not the server's checks': {box} {member}")
    suffix = on_duty_suffix(member["assignment"])
    if suffix and not box["lines"][ON_DUTY_LINE].endswith(suffix):
        raise SmokeFailure(f"the On Duty line does not name the merc's squad {suffix}: {box['lines'][ON_DUTY_LINE]}")
    # A gray line: no light under the mouse, and its click does nothing.
    gray = box["lines"][VEHICLE_LINE]
    spot = line_spot(box, VEHICLE_LINE)
    mouse_at(probe, guard, deadline, spot)
    hovered = frames_under_mouse(probe, guard, deadline, "frames over a gray line")
    if hovered["assign"]["boxes"][0]["highlight"] != -1:
        raise SmokeFailure(f"the gray line {gray!r} lit under the mouse: {hovered['assign']['boxes'][0]}")
    click(probe, guard, deadline, *spot, "LEFT")
    no_request(probe, guard, deadline, earlier, f"a click on the gray line {gray!r}")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == MAIN, "the box still open after a gray click")
    # Train opens the training box beside the box, level with the Train line, which stays lit.
    spot = lit(probe, guard, deadline, 0, TRAIN_LINE, "the Train line")
    click(probe, guard, deadline, *spot, "LEFT")
    trained = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["second"] == TRAINING and
                       v["assign"]["boxes"][1]["kind"] == TRAINING, "stock's training box")
    first, second = trained["assign"]["boxes"][0], trained["assign"]["boxes"][1]
    if (second["rect"][0] != first["rect"][0] + first["rect"][2] or
            second["rect"][1] != first["rect"][1] + first["line_height"] * TRAIN_LINE or first["highlight"] != TRAIN_LINE):
        raise SmokeFailure(f"the training box is not beside the Train line, or Train is not lit: {first} {second}")
    if len(second["lines"]) != TRAINING_LINES or \
            not same_shades(second, training_shading(member["assign_menu"]), (PRACTICE, TRAINING_CANCEL)):
        raise SmokeFailure(f"the training box's shading is not stock's: {second}")
    seen["training"] = second
    spot = lit(probe, guard, deadline, 1, PRACTICE, "the Practice line")
    click(probe, guard, deadline, *spot, "LEFT")
    stats = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["attribute"] and
                     v["assign"]["boxes"][2]["kind"] == ATTRIBUTE, "stock's attribute box")
    second, third = stats["assign"]["boxes"][1], stats["assign"]["boxes"][2]
    if (third["rect"][0] != second["rect"][0] + second["rect"][2] or third["rect"][1] != second["rect"][1] or
            second["highlight"] != PRACTICE or len(third["lines"]) != STATS + 1):
        raise SmokeFailure(f"the attribute box is not beside the training box, or Practice is not lit: {second} {third}")
    if (third["shaded"], third["secondary"]) != attribute_shading(member["trainable"]):
        raise SmokeFailure(f"the attribute box's shading is not the server's CanCharacterTrainStat: {third} {member}")
    seen["attribute"] = third
    untrainable = [stat for stat in range(STATS) if not member["trainable"] & (1 << stat)]
    if untrainable:
        click(probe, guard, deadline, *line_spot(third, untrainable[0]), "LEFT")
        no_request(probe, guard, deadline, earlier, f"a click on the gray stat {untrainable[0]}")
        wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["attribute"], "the attribute box after a gray stat")
        seen["gray_stat"] = untrainable[0]
    stat = STRENGTH if member["trainable"] & (1 << STRENGTH) else \
        next(stat for stat in range(STATS) if member["trainable"] & (1 << stat))
    if miss_line:
        x, y = third["rect"][0] + third["rect"][2] // 2, third["rect"][1] + third["rect"][3] + 3
        mouse_at(probe, guard, deadline, [x, y])
    else:
        x, y = lit(probe, guard, deadline, 2, stat, f"the stat {stat}")
    click(probe, guard, deadline, x, y, "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == NONE and
             v["assign"]["boxes"][0]["kind"] == NONE, "the menu closed")
    if miss_line:
        no_request(probe, guard, deadline, earlier, "the click below the attribute box (negative control)")
        raise SmokeFailure("the click below the attribute box closed the menu without a request (negative control)")
    receipt = receipt_after(probe, guard, deadline, earlier)
    if (receipt["action"] != SET_ASSIGNMENT or receipt["decision"] != actor[0] | (actor[1] << 16) or
            receipt["destination"] != [TRAIN_SELF, stat + 1] or receipt["outcome"] != APPLIED):
        raise SmokeFailure(f"the stat's click did not train merc {actor} in stat {stat}: {receipt}")
    both_show(probes, guard, deadline, actor, NATIVE[TRAIN_SELF], f"merc {actor} self-training")
    seen.update(stat=stat, receipt=receipt)
    return seen


def close_paths(probe, guard, timeout, actor):
    """A right click on the main box closes its submenus, Esc closes the menu,
    and so does a click off the boxes: none sends a request."""
    _, _, _, wait_map = _map()
    deadline = time.monotonic() + timeout
    earlier = last_request(probe, guard, deadline)
    shown, _ = open_menu(probe, guard, deadline, actor)
    box = shown["assign"]["boxes"][0]
    if on_duty_suffix(member_of(shown["team"], actor)["assignment"]) is not None:
        raise SmokeFailure(f"the trainer's On Duty line still names a squad: {box['lines'][ON_DUTY_LINE]}")
    spot = lit(probe, guard, deadline, 0, TRAIN_LINE, "the Train line")
    click(probe, guard, deadline, *spot, "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["second"] == TRAINING, "the training box")
    click(probe, guard, deadline, *line_spot(box, CANCEL_LINE), "RIGHT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == MAIN and v["assign"]["second"] == NONE and
             v["assign"]["boxes"][1]["kind"] == NONE, "a right click on the box closing the training box")
    close_with_escape(probe, guard, deadline, "Esc closing the menu")
    open_menu(probe, guard, deadline, actor)
    click(probe, guard, deadline, box["rect"][0] + box["rect"][2] // 2, box["rect"][1] + box["rect"][3] + 3, "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == NONE, "a click off the boxes closing them")
    no_request(probe, guard, deadline, earlier, "closing the menu")
    return {"actor": actor}


def ok_box(probe, guard, timeout, team_value):
    """A merc whose Doctor or Repair line stock shows yellow: its click brings
    stock's OK box with the merc's name, OK closes it and the menu stays; so
    does stock's o key on the box again."""
    _, middle, _, wait_map = _map()
    candidates = [(member, yellow_line(member)) for member in team_value["members"] if yellow_line(member)]
    if not candidates:
        return {"offered": False}
    member, (line, message) = candidates[0]
    actor = member["actor"]
    deadline = time.monotonic() + timeout
    earlier = last_request(probe, guard, deadline)
    open_menu(probe, guard, deadline, actor)
    spot = lit(probe, guard, deadline, 0, line, "the yellow line")
    click(probe, guard, deadline, *spot, "LEFT")
    boxed = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["message"] == message and
                     v["assign"]["message_shown"] and v["assign"]["first"] == MAIN, "stock's OK box")
    text = boxed["assign"]["text"]
    if member["name"] not in text:
        raise SmokeFailure(f"the OK box does not name merc {member['name']}: {text!r}")
    click(probe, guard, deadline, *middle(boxed["assign"]["button"]), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["message"] == NO_MESSAGE and
             not v["assign"]["message_shown"] and v["assign"]["first"] == MAIN, "OK closing the box, the menu staying")
    click(probe, guard, deadline, *lit(probe, guard, deadline, 0, line, "the yellow line again"), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["message"] == message and v["assign"]["message_shown"],
             "stock's OK box again")
    scoped_input(probe, wait_ui(probe, deadline, guard, lambda v: v["ready"]), KEY_O, deadline, guard)
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["message"] == NO_MESSAGE and
             not v["assign"]["message_shown"] and v["assign"]["first"] == MAIN, "the o key closing the box, the menu staying")
    close_with_escape(probe, guard, deadline, "Esc closing the menu")
    no_request(probe, guard, deadline, earlier, "the kit message")
    return {"offered": True, "actor": actor, "line": line, "text": text, "rect": boxed["assign"]["message_rect"]}


def assign_by_menu(probes, guard, timeout, team_value):
    """Doctor, Patient, and Repair > Items for a merc the server's checks offer
    each to: the order goes out, the server applies it, both lists show it."""
    _, _, _, wait_map = _map()
    probe = probes[0]
    results = []
    plans = ((DOCTOR, DOCTOR_LINE, DOCTOR_BIT), (PATIENT, PATIENT_LINE, PATIENT_BIT), (REPAIR, REPAIR_LINE, REPAIR_BIT))
    used = set()
    for kind, line, bit in plans:
        candidates = [member for member in team_value["members"] if member["assign_menu"] & bit and
                      tuple(member["actor"]) not in used and (kind != REPAIR or (member["sector"][2] == 0 and
                                                                                 member["assign_menu"] & REPAIR_ITEMS_BIT))]
        if not candidates:
            results.append({"kind": kind, "offered": False})
            continue
        actor = candidates[0]["actor"]
        used.add(tuple(actor))
        deadline = time.monotonic() + timeout
        earlier = last_request(probe, guard, deadline)
        open_menu(probe, guard, deadline, actor)
        spot = lit(probe, guard, deadline, 0, line, f"line {line}")
        click(probe, guard, deadline, *spot, "LEFT")
        if kind == REPAIR:
            repaired = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["second"] == REPAIR_BOX and
                                v["assign"]["boxes"][1]["kind"] == REPAIR_BOX, "stock's repair box")
            first, second = repaired["assign"]["boxes"][0], repaired["assign"]["boxes"][1]
            if (second["rect"][0] != first["rect"][0] + first["rect"][2] or
                    second["rect"][1] != first["rect"][1] + first["line_height"] * REPAIR_LINE or
                    (second["shaded"], second["secondary"]) != repair_shading(candidates[0]["assign_menu"])):
                raise SmokeFailure(f"the repair box is not stock's beside the Repair line: {first} {second}")
            spot = lit(probe, guard, deadline, 1, ITEMS, "the Items line")
            click(probe, guard, deadline, *spot, "LEFT")
        receipt = receipt_after(probe, guard, deadline, earlier)
        if (receipt["action"] != SET_ASSIGNMENT or receipt["decision"] != actor[0] | (actor[1] << 16) or
                receipt["destination"] != [kind, 0]):
            raise SmokeFailure(f"the menu's order for merc {actor} is not kind {kind}: {receipt}")
        if receipt["outcome"] == APPLIED:
            both_show(probes, guard, deadline, actor, NATIVE[kind], f"merc {actor} on assignment {kind}")
        elif receipt["outcome"] != NATIVE_REJECTED:
            raise SmokeFailure(f"the menu's order for merc {actor} was neither applied nor refused by stock: {receipt}")
        results.append({"kind": kind, "offered": True, "actor": actor, "receipt": receipt})
    return results


def server_menu(probes, guard, timeout, actor):
    """The lines that come from the server's menu for the merc: a box beside a
    box, its Cancel, a box of sectors, and an order that both lists show."""
    _, _, _, wait_map = _map()
    probe = probes[0]
    deadline = time.monotonic() + timeout
    open_menu(probe, guard, deadline, actor)
    shown = wait_map(probe, guard, deadline, A9, lambda v: green(v["assign"]["boxes"][0], EXPLORATION_LINE) and
                     green(v["assign"]["boxes"][0], MOVE_ITEMS_LINE), "the server's lines in the main box")
    seen = {"actor": actor, "main": shown["assign"]["boxes"][0]}
    click(probe, guard, deadline, *lit(probe, guard, deadline, 0, TRAIN_LINE, "the Train line"), "LEFT")
    trained = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["boxes"][1]["kind"] == TRAINING, "the training box")
    if green(trained["assign"]["boxes"][1], TEAMMATES):
        click(probe, guard, deadline, *lit(probe, guard, deadline, 1, TEAMMATES, "Teammates"), "LEFT")
        stats = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["boxes"][2]["kind"] == ATTRIBUTE and
                         v["assign"]["boxes"][1]["highlight"] == TEAMMATES, "the stats to teach")
        seen["teach"] = stats["assign"]["boxes"][2]
        click(probe, guard, deadline, *lit(probe, guard, deadline, 2, STATS, "the stats' Cancel"), "LEFT")
        wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["boxes"][2]["kind"] == NONE and
                 v["assign"]["boxes"][1]["kind"] == TRAINING, "Cancel closing the stats only")
    click(probe, guard, deadline, *lit(probe, guard, deadline, 1, TRAINING_CANCEL, "the training box's Cancel"), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == MAIN and
             v["assign"]["boxes"][1]["kind"] == NONE, "the main box alone")
    click(probe, guard, deadline, *lit(probe, guard, deadline, 0, MOVE_ITEMS_LINE, "Move items"), "LEFT")
    moving = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["boxes"][1]["kind"] == MOVE_ITEMS_BOX,
                      "stock's box of sectors")
    seen["sectors"] = moving["assign"]["boxes"][1]
    cancel = len(seen["sectors"]["lines"]) - 1
    click(probe, guard, deadline, *lit(probe, guard, deadline, 1, cancel, "the box of sectors' Cancel"), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == MAIN and
             v["assign"]["boxes"][1]["kind"] == NONE, "the main box alone again")
    click(probe, guard, deadline, *lit(probe, guard, deadline, 0, EXPLORATION_LINE, "Exploration"), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == NONE and
             v["assign"]["boxes"][0]["kind"] == NONE, "the menu closed once the server answered")
    both_show(probes, guard, deadline, actor, NATIVE_EXPLORATION, f"merc {actor} exploring")
    return seen


def menu_holds_time(probes, guard, timeout):
    """Stock's AllowedToTimeCompress: under the menu the time leader's run key
    and Space send no time request."""
    _, _, _, wait_map = _map()
    deadline = time.monotonic() + timeout
    campaigns = paired_query(probes, "CAMPAIGN", "campaign", deadline, guard)
    leader = probes[next(index for index, value in enumerate(campaigns) if value.get("local_leader"))]
    ui = wait_ui(leader, deadline, guard, lambda v: v["ready"] and not v["time_pending"] and not v["action_pending"])
    before = (ui["time_result"] or {}).get("request_id", 0)
    value = wait_map(leader, guard, deadline, A9, lambda v: v["shown"] and v["team"]["shown"] and v["team"]["count"] > 0,
                     "the leader's list")
    actor = value["team"]["order"][value["team"]["first"]]
    open_menu(leader, guard, deadline, actor)
    for key, name in (("SPACE", "Space"), ("PLUS", "+")):
        wait_ui(leader, deadline, guard, lambda v: v["ready"] and not v["time_pending"])
        map_key(leader, guard, deadline, key)
        time.sleep(2)
        after = wait_ui(leader, deadline, guard, lambda v: v["ready"])
        if after["time_pending"] or (after["time_result"] or {}).get("request_id", 0) != before:
            raise SmokeFailure(f"{name} sent a time request under the open assignment menu: {after['time_result']}")
    close_with_escape(leader, guard, deadline, "Esc closing the leader's menu")
    return {"actor": actor}


def squad_box(probe, guard, deadline, actor, what):
    """Open the merc's menu and click its green On Duty line: stock's squad box
    beside the main box at its top (DetermineBoxPositions), On Duty lit, a
    line a listed squad with its headcount of stock's squad size, then
    Cancel, shaded by the server's CanCharacterSquad."""
    _, _, _, wait_map = _map()
    shown, _ = open_menu(probe, guard, deadline, actor)
    box = shown["assign"]["boxes"][0]
    if box["shaded"] & (1 << ON_DUTY_LINE) or box["secondary"] & (1 << ON_DUTY_LINE):
        raise SmokeFailure(f"{what}: the On Duty line is not green: {box} {member_of(shown['team'], actor)}")
    spot = lit(probe, guard, deadline, 0, ON_DUTY_LINE, f"{what}: the On Duty line")
    click(probe, guard, deadline, *spot, "LEFT")
    opened = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["second"] == SQUAD and
                      v["assign"]["boxes"][1]["kind"] == SQUAD, f"{what}: stock's squad box")
    first, second = opened["assign"]["boxes"][0], opened["assign"]["boxes"][1]
    listed = opened["team"]
    joins = squad_joins(member_of(listed, actor))
    if (second["rect"][0] != first["rect"][0] + first["rect"][2] or second["rect"][1] != first["rect"][1] or
            first["highlight"] != ON_DUTY_LINE):
        raise SmokeFailure(f"{what}: the squad box is not beside the main box's top, or On Duty is not lit: "
                           f"{first} {second}")
    if not joins or len(joins) != listed["squad_lines"] or len(second["lines"]) != len(joins) + 1 or \
            not second["lines"][-1]:
        raise SmokeFailure(f"{what}: the squad box does not list the server's {listed['squad_lines']} squads and "
                           f"Cancel: {second['lines']} {joins}")
    for squad, line in enumerate(second["lines"][:-1]):
        if not line.endswith(f"( {listed['squad_counts'][squad]}/{listed['squad_size']} )"):
            raise SmokeFailure(f"{what}: squad {squad + 1}'s line is not stock's headcount: {line!r} "
                               f"{listed['squad_counts']} {listed['squad_size']}")
    if (second["shaded"], second["secondary"]) != squad_shading(joins):
        raise SmokeFailure(f"{what}: the squad box's shading is not the server's CanCharacterSquad: {second} {joins}")
    return opened, joins


def squad_by_menu(probes, guard, timeout):
    """On Duty > a squad through stock's squad box: the merc's own squad closes
    the menu without a request; a squad stock refuses (if the box shows one)
    brings stock's box naming the merc, whose OK leaves the squad box; a squad
    the merc can join sends the order, and both lists show the merc on it."""
    _, middle, mouse_at, wait_map = _map()
    probe = probes[0]
    deadline = time.monotonic() + timeout
    value = wait_map(probe, guard, deadline, A9, lambda v: v["shown"] and v["team"]["shown"] and
                     v["team"]["squad_lines"] > 0, "the list with the squad box's squads")
    listed = value["team"]
    rows = listed["order"][listed["first"]:listed["first"] + min(listed["count"], listed["shown_rows"])]
    able = [actor for actor in rows if member_of(listed, actor)["assign_menu"] & ON_DUTY_BIT]
    on_squad = [actor for actor in able if 0 <= member_of(listed, actor)["assignment"] < NATIVE_ON_DUTY]
    off_duty = [actor for actor in able if member_of(listed, actor)["assignment"] >= NATIVE_ON_DUTY and
                JOIN_CAN in squad_joins(member_of(listed, actor))]
    if not on_squad or not off_duty:
        raise SmokeFailure(f"the list lacks a merc on a squad or one off duty who can join one: {listed['members']}")
    seen = {"squad_size": listed["squad_size"], "squad_lines": listed["squad_lines"]}

    # The merc's own squad: yellow, and its click closes the menu without an order.
    actor = on_squad[0]
    earlier = last_request(probe, guard, deadline)
    opened, joins = squad_box(probe, guard, deadline, actor, f"merc {actor}")
    own = member_of(opened["team"], actor)["assignment"]
    if own >= len(joins) or joins[own] != ALREADY_IN:
        raise SmokeFailure(f"merc {actor}'s own squad {own + 1} is not listed as theirs: {joins}")
    click(probe, guard, deadline, *lit(probe, guard, deadline, 1, own, "the merc's own squad"), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == NONE and v["assign"]["boxes"][0]["kind"] == NONE,
             "the merc's own squad closing the menu")
    no_request(probe, guard, deadline, earlier, "a click on the merc's own squad")
    seen["own"] = {"actor": actor, "squad": own, "box": opened["assign"]["boxes"][1]}

    # A merc off duty: a squad stock refuses (if any) says why; one it can join assigns.
    actor = off_duty[0]
    name = member_of(listed, actor)["name"]
    earlier = last_request(probe, guard, deadline)
    opened, joins = squad_box(probe, guard, deadline, actor, f"merc {actor}")
    refused = [squad for squad, join in enumerate(joins) if join in JOIN_MESSAGE]
    if refused:
        squad = refused[0]
        message = JOIN_MESSAGE[joins[squad]]
        box = opened["assign"]["boxes"][1]
        if joins[squad] == JOIN_CANNOT:
            mouse_at(probe, guard, deadline, line_spot(box, squad))
            hovered = frames_under_mouse(probe, guard, deadline, "frames over a gray squad")
            if hovered["assign"]["boxes"][1]["highlight"] != -1:
                raise SmokeFailure(f"the gray squad {squad + 1} lit under the mouse: {hovered['assign']['boxes'][1]}")
            click(probe, guard, deadline, *line_spot(box, squad), "LEFT")
        else:
            click(probe, guard, deadline, *lit(probe, guard, deadline, 1, squad, f"the refused squad {squad + 1}"), "LEFT")
        boxed = wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["message"] == message and
                         v["assign"]["message_shown"] and v["assign"]["message_squad"] == squad and
                         v["assign"]["second"] == SQUAD, f"stock's box for squad {squad + 1}")
        if name not in boxed["assign"]["text"]:
            raise SmokeFailure(f"stock's box does not name merc {name}: {boxed['assign']['text']!r}")
        click(probe, guard, deadline, *middle(boxed["assign"]["button"]), "LEFT")
        wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["message"] == NO_MESSAGE and
                 not v["assign"]["message_shown"] and v["assign"]["second"] == SQUAD, "OK leaving the squad box")
        no_request(probe, guard, deadline, earlier, f"the refused squad {squad + 1}")
        seen["refused"] = {"squad": squad, "join": joins[squad], "text": boxed["assign"]["text"]}
    # The last squad the merc can join (the empty last one, when the box lists it).
    target = max(squad for squad, join in enumerate(joins) if join == JOIN_CAN)
    count = opened["team"]["squad_counts"][target]
    lines = opened["team"]["squad_lines"]
    click(probe, guard, deadline, *lit(probe, guard, deadline, 1, target, f"squad {target + 1}"), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["assign"]["first"] == NONE and v["assign"]["boxes"][0]["kind"] == NONE,
             "the squad's click closing the menu")
    receipt = receipt_after(probe, guard, deadline, earlier)
    if (receipt["action"] != SET_ASSIGNMENT or receipt["decision"] != actor[0] | (actor[1] << 16) or
            receipt["destination"] != [SQUAD_KIND, target + 1] or receipt["outcome"] != APPLIED):
        raise SmokeFailure(f"squad {target + 1}'s click did not put merc {actor} on it: {receipt}")
    both_show(probes, guard, deadline, actor, target, f"merc {actor} on squad {target + 1}")
    # The headcount, and the box's squads once the merc fills the empty last one.
    grows = count == 0 and target == lines - 1 and lines < SQUADS
    for other in probes:
        wait_map(other, guard, deadline, A9, lambda v: v["team"]["squad_counts"][target] == count + 1 and
                 v["team"]["squad_lines"] == lines + (1 if grows else 0),
                 f"squad {target + 1}'s headcount {count + 1}" + (f" and {lines + 1} squads listed" if grows else ""))
    seen["joined"] = {"actor": actor, "squad": target, "receipt": receipt, "headcount": count + 1,
                      "lines": [lines, lines + (1 if grows else 0)], "box": opened["assign"]["boxes"][1]}
    return seen


def menu_follows_row(probes, guard, timeout):
    """Client B dismisses the first merc on client A's list while A's menu is
    open for the last one: A's list closes up, and the open box moves up with
    its merc's row (stock works giBoxY out from the row every frame)."""
    team, _, _, wait_map = _map()
    deadline = time.monotonic() + timeout
    value = wait_map(probes[0], guard, deadline, A9, lambda v: v["shown"] and v["team"]["shown"] and
                     v["team"]["count"] >= 2, "client A's list")
    listed = value["team"]
    shown = listed["order"][listed["first"]:listed["first"] + min(listed["count"], listed["shown_rows"])]
    leaving, actor = shown[0], shown[-1]
    opened, _ = open_menu(probes[0], guard, deadline, actor)
    before = opened["assign"]["boxes"][0]["rect"]
    row = opened["team"]["order"].index(actor) - opened["team"]["first"]
    balance = contracts.settled_balance(probes, guard, timeout)
    receipt, _ = contracts.decide(probes[1], guard, timeout, contracts.DISMISS, leaving, balance)
    if receipt["outcome"] != APPLIED:
        raise SmokeFailure(f"client B's dismissal of merc {leaving} was not applied: {receipt}")
    moved = wait_map(probes[0], guard, deadline, A9, lambda v: leaving not in v["team"]["order"] and
                     v["assign"]["first"] == MAIN and v["assign"]["merc"] == actor and
                     v["assign"]["boxes"][0]["kind"] == MAIN, "client A's list without the dismissed merc, the menu open")
    now = moved["team"]["order"].index(actor) - moved["team"]["first"]
    cell = team.cell(moved["team"], team.ASSIGNMENT_CELL, now)
    box = moved["assign"]["boxes"][0]["rect"]
    if now != row - 1 or box[1] != cell[1] or box[1] >= before[1] or box[0] != before[0]:
        raise SmokeFailure(f"the open box did not move up with merc {actor}'s row: row {row} -> {now}, "
                           f"box {before} -> {box}, cell {cell}")
    close_with_escape(probes[0], guard, deadline, "Esc closing the menu")
    return {"actor": actor, "dismissed": leaving, "rows": [row, now], "box": [before, box]}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("assignment menu probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-assign-menu-"))
    print(f"Installed assignment menu logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_native_victory_assignment_menu", "seeded_native_fixture": True,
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

        _, _, _, wait_map = _map()
        value = wait_map(probes[0], guard, time.monotonic() + timeout, A9, lambda v: v["shown"] and v["team"]["shown"] and
                         v["team"]["count"] > 0 and all("assign_menu" in m for m in v["team"]["members"]), "the list")
        listed = value["team"]
        evidence["team"] = [{key: member[key] for key in ("actor", "name", "assignment", "life", "vehicle", "epc",
                                                           "assign_menu", "trainable", "squad_join", "sector")}
                            for member in listed["members"]]
        trainers = [actor for actor in listed["order"] if not member_of(listed, actor)["vehicle"] and
                    member_of(listed, actor)["assign_menu"] & PRACTISE_BIT and member_of(listed, actor)["trainable"]]
        if not trainers:
            raise SmokeFailure(f"no merc on the list may practise a stat: {evidence['team']}")
        # Stock's squad boxes (F2): every merc is in a squad, so the map draws
        # only stock's yellow on-duty boxes.
        yellow = wait_map(probes[0], guard, time.monotonic() + timeout, A9,
                          lambda v: v["drawn_box_kinds"][0] > 0 and v["drawn_box_kinds"][1:] == [0, 0],
                          "only stock's yellow squad boxes")["drawn_box_kinds"][0]
        # 1. Train > Practice > a stat (a gray line and a gray stat on the way do nothing).
        evidence["train"] = train_by_menu(probes, guard, timeout, trainers[0], args.miss_line)
        # F2: the practising merc leaves the squad's yellow boxes for stock's
        # dull yellow assigned box (ShowAssignedTeam), on both clients.
        evidence["boxes"] = {"before": [yellow, 0, 0], "after": [
            wait_map(probe, guard, time.monotonic() + timeout, A9,
                     lambda v: v["drawn_box_kinds"] == [yellow - 1, 1, 0],
                     f"{yellow - 1} yellow boxes and stock's dull yellow box for the practising merc")["drawn_box_kinds"]
            for probe in probes]}
        # 2. The ways the menu closes without a request.
        evidence["close"] = close_paths(probes[0], guard, timeout, trainers[0])
        # 3. Stock's kit message for a yellow line.
        value = wait_map(probes[0], guard, time.monotonic() + timeout, A9, lambda v: v["team"]["shown"], "the list")
        evidence["ok_box"] = ok_box(probes[0], guard, timeout, value["team"])
        # 4. Doctor, Patient, Repair > Items.
        value = wait_map(probes[0], guard, time.monotonic() + timeout, A9, lambda v: v["team"]["shown"], "the list")
        evidence["assigned"] = assign_by_menu(probes, guard, timeout, value["team"])
        # 4b. The server's menu: teaching, moving items, exploring.
        evidence["server_menu"] = server_menu(probes, guard, timeout, trainers[0])
        # 5. The time leader's keys under the menu.
        evidence["menu_holds_time"] = menu_holds_time(probes, guard, timeout)
        # 6. On Duty > a squad through stock's squad box.
        evidence["squads"] = squad_by_menu(probes, guard, timeout)
        # 7. Militia > the militia box, its Train gray in Omerta.
        evidence["militia"] = militia_gray(probes, guard, timeout)
        # 8. The open box keeps to its merc's row as another player's dismissal
        # closes up the list (last: it removes a merc).
        evidence["follows_row"] = menu_follows_row(probes, guard, timeout)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        offered = [item for item in evidence["assigned"] if item["offered"]]
        print(f"PASS: stock's assignment menu set merc {evidence['train']['actor']} to practise stat "
              f"{evidence['train']['stat']} through Train > Practice (both lists show it); gray lines did nothing; "
              f"a right click, Esc and a click off the boxes closed them without a request; "
              f"the kit message was {'shown and closed with OK and the o key' if evidence['ok_box']['offered'] else 'not offered'}; "
              f"{len(offered)} more orders went out "
              f"({[(item['kind'], item['receipt']['outcome']) for item in offered]}); "
              f"the leader's run key and Space sent nothing under the menu; "
              f"merc {evidence['squads']['own']['actor']}'s own squad closed the squad box without a request, "
              f"{'squad ' + str(evidence['squads']['refused']['squad'] + 1) + ' brought stock' + chr(39) + 's refusal, ' if 'refused' in evidence['squads'] else ''}"
              f"and merc {evidence['squads']['joined']['actor']} joined squad {evidence['squads']['joined']['squad'] + 1} "
              f"(squads listed {evidence['squads']['joined']['lines'][0]} -> {evidence['squads']['joined']['lines'][1]}); "
              f"merc {evidence['militia']['actor']}'s militia box showed Train gray in Omerta, which did nothing, "
              f"and Cancel closed it; "
              f"as client B dismissed merc "
              f"{evidence['follows_row']['dismissed']}, client A's open box moved from row "
              f"{evidence['follows_row']['rows'][0]} to {evidence['follows_row']['rows'][1]} with merc "
              f"{evidence['follows_row']['actor']}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed assignment menu failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "assign-menu-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
