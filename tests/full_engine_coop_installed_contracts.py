#!/usr/bin/env python3
"""Installed contract decisions: the day-7 starter contracts end in co-op.

Two clients win the starter battle (seeded) and return to the map. The time
leader runs the clock (Meanwhile scenes are skipped) until the starter AIM
contracts end: the server must then hold the clock (time requests refused,
world time still) and publish the count of ended contracts on both clients.
Client A decides every ended contract with stock's contract menu (S2b): a
click in the merc's contract column of the team list opens the menu beside
the mouse, with stock's lines, the merc's prices and stock's shading for the
shared balance; one merc is extended by a week (the shared balance pays the
stock weekly salary and the contract end moves), one is dismissed (Dismiss,
then YES in stock's "Are you sure?"; it leaves the roster), the rest are
extended by a day. A click in a merc's sleep column then asks for stock's
sleep or wake for that merc. With no contract left to decide the clock runs
again. Seeded victory only; queued Screen input, not physical OS input or
painted pixels. --miss-line is the negative control: the menu click lands
just below the menu, which closes it without a request.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_assignments import press, shared_balance
from full_engine_coop_installed_campaign import (
    TIME_SIXTY_MINUTES, apply_time, clock_caught_up, clock_status, map_key, next_time_key, paired_query,
    qualification_guard, query, scoped_input, wait_ui,
)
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
KEY_ESC = 8
# Campaign actions and time actions.
SET_ASSIGNMENT, EXTEND_CONTRACT, DISMISS_MERC, SKIP_MEANWHILE = 14, 15, 16, 10
APPLIED, NATIVE_REJECTED = 1, 6
MERC_REFUSES = 6  # DedicatedCoopContractCode::MercRefuses
ASSIGNMENT_REFUSED = 6  # DedicatedCoopAssignmentCode::Refused (a stock gate said no)
REST, WAKE = 7, 8  # the co-op assignment codes the sleep column sends
TIME_PAUSE, TIME_SIXTY_MINUTES, TIME_NATIVE_BLOCKED = 1, 4, 5
# Stock's contract menu lines (CONTRACT_MENU_*) and the model's states.
FUNDS, SPACE, ONE_DAY, ONE_WEEK, TWO_WEEKS, DISMISS, CANCEL = range(7)
CLOSED, MENU, QUESTION = 0, 1, 2
OKLIFE = 15
ASSIGNMENT_DEAD, ASSIGNMENT_POW = 57, 59  # Strategic/Assignments.h
A9 = [9, 1]


def escape_until(probe, guard, deadline, closed, what, presses=4):
    """Esc on the map until `closed` holds. Stock's Esc ends a map message first,
    then a line somebody says, and only then closes the menu, so a merc who talks
    takes the first one. Never pressed again once the menu is gone: then it would
    do the next thing in stock's chain."""
    _, _, _, wait_map = _map()
    for press in range(1, presses + 1):
        ui = wait_ui(probe, deadline, guard, lambda v: v["ready"])
        scoped_input(probe, ui, KEY_ESC, deadline, guard)
        try:
            return wait_map(probe, guard, deadline, A9, closed, f"{what} ({press} presses)", within=5)
        except SmokeFailure:
            if press == presses:
                raise


def _map():
    """The map probes' helpers, imported late: they import this module (press_run, skip_scene)."""
    import full_engine_coop_installed_map_team as team
    import full_engine_coop_installed_map_time as clock
    import full_engine_coop_installed_map_travel as travel
    return team, clock.middle, travel.mouse_at, travel.wait_map


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=600)
    parser.add_argument("--miss-line", action="store_true",
                        help="negative control: click just below the contract menu instead of its line")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 1800:
        parser.error("timeout must be 1..1800 seconds")
    return args


def ready_campaigns(probes, guard, deadline):
    """Both clients' campaign status once each is ready (after re-admission the
    first replies carry no status yet)."""
    while time.monotonic() < deadline:
        campaigns = paired_query(probes, "CAMPAIGN", "campaign", deadline, guard)
        if all(value.get("ready") for value in campaigns):
            return campaigns
        time.sleep(0.2)
    raise SmokeFailure("the clients never reported a ready campaign status")


def packed(actor):
    """A merc as the campaign actions address him (slot | incarnation << 16)."""
    return actor[0] | (actor[1] << 16)


def shaded_lines(member, balance):
    """HandleShadingOfLinesForContractMenu for one merc: the extensions need an AIM merc
    well enough to decide and the price in the bank (stock compares the day's price unsigned)."""
    mask = 0
    for line, price in zip((ONE_DAY, ONE_WEEK, TWO_WEEKS), member["salary"]):
        if (not member["aim"] or member["life"] < OKLIFE or
                (price > (balance & 0xFFFFFFFF) if line == ONE_DAY else price > balance)):
            mask |= 1 << line
    return mask


def member_of(team, actor):
    return next(member for member in team["members"] if member["actor"] == actor)


def roster_row(economy, actor):
    rows = [row for row in economy.get("roster", []) if row["actor"] == list(actor)]
    return rows[0] if len(rows) == 1 else None


def skip_scene(probes, guard, timeout, evidence):
    """Skip a shared Meanwhile scene from the non-leader with the N of stock's box."""
    deadline = time.monotonic() + timeout
    views = paired_query(probes, "MEANWHILE_UI", "meanwhile_ui", deadline, guard)
    if not all(view.get("ready") and view.get("enabled") and not view.get("pending") for view in views):
        return False
    campaigns = ready_campaigns(probes, guard, deadline)
    sender = next(index for index, value in enumerate(campaigns) if not value["local_leader"])
    view = views[sender]
    scope = (view["session"], view["control_revision"], view["groups_revision"], view["notice"])
    before = query(probes[sender], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
    previous = (before["action_result"] or {}).get("request_id", 0)
    # Stock's box answers on one key: N, or Esc, is its Skip button.
    while time.monotonic() < deadline and not view["box"]["shown"]:
        time.sleep(0.02)
        view = query(probes[sender], "MEANWHILE_UI", "meanwhile_ui", deadline, guard)
        if not view.get("ready") or (view["session"], view["control_revision"], view["groups_revision"], view["notice"]) != scope:
            raise SmokeFailure("the Meanwhile scene changed before its box was drawn")
    request = probes[sender].send("MEANWHILE_INPUT", *scope, 4)
    probes[sender].receive(request, "meanwhile_input", deadline, guard)
    while time.monotonic() < deadline:
        ui = query(probes[sender], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
        result = ui["action_result"]
        if result and result["request_id"] > previous and result["action"] == SKIP_MEANWHILE:
            if result["outcome"] != 1:
                raise SmokeFailure(f"the Meanwhile skip was not applied: {result}")
            evidence.setdefault("scenes_skipped", []).append(view["scene"])
            return True
        time.sleep(0.05)
    raise SmokeFailure("the Meanwhile skip never settled")


def press_run(probe, guard, last_time, evidence):
    """The leader runs the clock at 60 min/sec with stock's time controls under
    the map (S3): + starts stopped time at 5 minutes and steps it up to 60.
    Each press goes against an idle Screen once the client shows the last
    answer, waits at most ten seconds (polling twice a second) for its
    receipt and records the outcome; a refusal ends the run. Returns the
    newest time receipt id seen."""
    for _ in range(3):
        deadline = time.monotonic() + 10
        ui = query(probe, "CAMPAIGN_UI", "campaign_ui", deadline, guard)
        if not ui.get("ready") or not ui["enabled"] or ui["time_pending"] or ui["action_pending"]:
            return last_time
        last_time = max(last_time, (ui["time_result"] or {}).get("request_id", 0))
        step = next_time_key(clock_status(probe, deadline, guard), TIME_SIXTY_MINUTES)
        if step is None:
            return last_time
        try:
            map_key(probe, guard, deadline, step[0])
        except SmokeFailure as error:
            evidence.setdefault("run_refusals", []).append(str(error)[:120])
            return last_time
        result = None
        while time.monotonic() < deadline and result is None:
            ui = query(probe, "CAMPAIGN_UI", "campaign_ui", deadline, guard)
            answer = ui.get("time_result") if ui.get("ready") else None
            if answer and answer["request_id"] > last_time and not ui["time_pending"]:
                result = answer
            else:
                time.sleep(0.5)
        if result is None:
            return last_time
        evidence.setdefault("run_outcomes", []).append(result["outcome"])
        last_time = result["request_id"]
        # The next press works from the clock the client shows; a clock the
        # server stopped meanwhile ends the run.
        if result["outcome"] != 1 or not clock_caught_up(probe, deadline + 10, guard, result, step[1]):
            return last_time
    return last_time


def run_until_contracts_due(probes, guard, timeout, evidence):
    """The leader runs the clock until the server reports ended contracts.
    Polls gently (days of game time pass) and presses run only against an idle
    leader Screen, tracking the last time receipt so none is reused."""
    deadline = time.monotonic() + timeout
    campaigns = ready_campaigns(probes, guard, deadline)
    leader = next(index for index, value in enumerate(campaigns) if value["local_leader"])
    last_time = 0
    while time.monotonic() < deadline:
        campaigns = ready_campaigns(probes, guard, deadline)
        due = [value.get("contracts_due", 0) for value in campaigns]
        if due[0] and due[0] == due[1]:
            evidence["contracts_due"] = due[0]
            evidence["due_at_world_seconds"] = campaigns[0]["world_seconds"]
            return leader, campaigns
        if skip_scene(probes, guard, 60, evidence):
            continue
        if any(value["arrival"]["decision"] for value in campaigns):
            raise SmokeFailure(f"an arrival decision interrupted the week: {campaigns[0]['arrival']}")
        if not campaigns[0]["compression_active"]:
            last_time = press_run(probes[leader], guard, last_time, evidence)
        time.sleep(2.0)
    raise SmokeFailure("no starter contract ended within the timeout")


def due_contracts(roster, now):
    """The mercs whose contract has ended, as the server counts them: not the dead, captured or still on their way,
    who stay in the list."""
    return sorted(row["actor"] for row in roster if 0 < row["contract_end_minutes"] <= now and not row["pending_hire"] and
                  row["assignment"] not in (ASSIGNMENT_DEAD, ASSIGNMENT_POW))


def next_due(probe, guard, timeout):
    """A merc whose contract has ended, from the client's own replicated roster (None: none)."""
    deadline = time.monotonic() + timeout
    campaign = query(probe, "CAMPAIGN", "campaign", deadline, guard)
    economy = query(probe, "ECONOMY", "economy", deadline, guard)
    now = campaign["world_seconds"] // 60
    due = due_contracts(economy.get("roster", []), now)
    return due[0] if due else None


def listed_row(probe, guard, deadline, actor, what):
    """The map showing the list with no contract menu open, and the merc's shown row."""
    _, _, _, wait_map = _map()
    value = wait_map(probe, guard, deadline, A9, lambda v: v["shown"] and v["team"]["shown"] and
                     v["contract"]["state"] == CLOSED and actor in v["team"]["order"], what)
    team = value["team"]
    row = team["order"].index(actor) - team["first"]
    if not 0 <= row < min(team["count"], team["shown_rows"]):
        raise SmokeFailure(f"merc {actor} is not on the list's shown rows: {team}")
    return value, row


def next_choice(decisions):
    """Each decision proves what is still unproven: first a week extension,
    then a dismissal (stock's "Are you sure?"), then a day for the rest. A merc
    whom stock's WillMercRenew lets go is dismissed instead, so the next merc
    is offered the week."""
    applied = {d["choice"] for d in decisions if d["receipt"]["outcome"] == APPLIED}
    if ONE_WEEK not in applied:
        return ONE_WEEK
    if DISMISS not in applied:
        return DISMISS
    return ONE_DAY


def map_boxes(probe, guard, deadline):
    """The boxes of the shared book on this client's map (the test client's MAP_BOXES). It answers them
    by itself: OK, a leaving merc's gear stays where the merc is, time stays stopped."""
    return query(probe, "MAP_BOXES", "map_boxes", deadline, guard)


def dismissed(probe, guard, deadline, actor, earlier, answered):
    """A dismissal has no receipt of its own: the server asks this player where the gear goes, and with
    the answer the merc leaves the list. Told as the receipt of the old request."""
    _, _, _, wait_map = _map()
    wait_map(probe, guard, deadline, A9, lambda v: v["shown"] and v["team"]["shown"] and actor not in v["team"]["order"],
             f"merc {actor} gone from the list")
    boxes = map_boxes(probe, guard, deadline)
    if boxes["answered"] <= answered or not boxes["last_text"]:
        raise SmokeFailure(f"merc {actor} left without stock's box about the gear: {boxes}")
    return {"action": DISMISS_MERC, "decision": packed(actor), "destination": [0, 0], "outcome": APPLIED,
            "native_detail": 0, "request_id": earlier, "gear_box": boxes["last_text"]}


def decide(probe, guard, timeout, choice, actor, balance, miss_line=False):
    """Stock's contract menu: a click in the merc's contract column, then the
    choice's line (for Dismiss, then YES in stock's "Are you sure?"); the receipt
    and what the menu showed."""
    team, middle, mouse_at, wait_map = _map()
    deadline = time.monotonic() + timeout
    ui = wait_ui(probe, deadline, guard, lambda v: v["ready"] and v["enabled"] and not v["action_pending"])
    earlier = (ui["action_result"] or {}).get("request_id", 0)
    answered = map_boxes(probe, guard, deadline)["answered"]
    value, row = listed_row(probe, guard, deadline, actor, f"merc {actor} in the list")
    member = member_of(value["team"], actor)
    spot = middle(team.cell(value["team"], team.DEPARTURE_CELL, row))
    # The contract cell glows under the mouse (ContractListRegionBoxGlow) ...
    mouse_at(probe, guard, deadline, spot)
    wait_map(probe, guard, deadline, A9, lambda v: v["team"]["contract_line"] == v["team"]["first"] + row and
             v["team"]["rows"][row]["contract_glow"], f"merc {actor}'s contract cell glowing under the mouse")
    click(probe, guard, deadline, *spot, "LEFT")
    # ... and goes out once the menu's screen mask takes the mouse.
    shown = wait_map(probe, guard, deadline, A9, lambda v: v["contract"]["state"] == MENU and
                     v["contract"]["merc"] == actor and v["contract"]["menu"] and
                     not any(line["contract_glow"] for line in v["team"]["rows"]) and
                     v["team"]["order"][v["team"]["selected_row"]] == actor,
                     f"stock's contract menu for merc {actor}")
    menu = shown["contract"]
    lines = menu["lines"]
    if (not lines[FUNDS] or lines[SPACE] or not lines[DISMISS] or not lines[CANCEL] or
            any(str(price) not in lines[line].replace(",", "")
                for line, price in zip((ONE_DAY, ONE_WEEK, TWO_WEEKS), member["salary"]))):
        raise SmokeFailure(f"the menu does not show stock's lines with the merc's prices: {lines} {member}")
    if menu["shaded"] != shaded_lines(member, balance):
        raise SmokeFailure(f"the menu's shading is not stock's for balance {balance}: {menu['shaded']} {member}")
    if menu["menu_rect"][0] < spot[0] or menu["shaded"] & (1 << choice):
        raise SmokeFailure(f"the menu is not beside the click, or the choice is shaded: {menu} {spot}")
    x = menu["menu_rect"][0] + menu["menu_rect"][2] // 2
    y = menu["line_top"] + menu["line_height"] * choice + menu["line_height"] // 2
    if miss_line:
        y = menu["menu_rect"][1] + menu["menu_rect"][3] + 3
    mouse_at(probe, guard, deadline, [x, y])
    if not miss_line:
        wait_map(probe, guard, deadline, A9, lambda v: v["contract"]["drawn_highlight"] == choice,
                 f"the menu's line {choice} lit under the mouse")
    click(probe, guard, deadline, x, y, "LEFT")
    seen = {"menu": menu, "spot": spot, "line": [x, y],
            "price": 0 if choice == DISMISS else member["salary"][choice - ONE_DAY]}
    if choice == DISMISS and not miss_line:
        asked = wait_map(probe, guard, deadline, A9, lambda v: v["contract"]["state"] == QUESTION and
                         v["contract"]["question"] and v["contract"]["merc"] == actor and not v["contract"]["menu"],
                         "stock's \"Are you sure?\"")
        seen["question"] = {"rect": asked["contract"]["question_rect"], "buttons": asked["contract"]["buttons"]}
        click(probe, guard, deadline, *middle(asked["contract"]["buttons"][0]), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["contract"]["state"] == CLOSED and not v["contract"]["menu"] and
             not v["contract"]["question"], "the menu closed")
    if miss_line:
        time.sleep(3)
        after = wait_ui(probe, deadline, guard, lambda v: v["ready"])
        if (after["action_result"] or {}).get("request_id", 0) == earlier and not after["action_pending"]:
            raise SmokeFailure("the click below the menu closed it without a contract request (negative control)")
    elif choice == DISMISS:
        return dismissed(probe, guard, deadline, actor, earlier, answered), seen
    done = wait_ui(probe, deadline, guard, lambda v: not v["action_pending"] and v["action_result"] is not None and
                   v["action_result"]["request_id"] > earlier)
    receipt = done["action_result"]
    expected = DISMISS_MERC if choice == DISMISS else EXTEND_CONTRACT
    length = 0 if choice == DISMISS else choice - ONE_DAY + 1
    if receipt["action"] != expected or receipt["decision"] != packed(actor) or receipt["destination"][0] != length:
        raise SmokeFailure(f"the contract receipt does not match the menu's choice for merc {actor}: {receipt}")
    return receipt, seen


def settled_balance(probes, guard, timeout, predicate=lambda balance: True):
    """The shared balance once both replicas agree on a value `predicate`
    accepts and it held for two seconds: a decision's charge, or the medical
    deposit stock refunds a dismissed merc, has landed (the clock is held, so
    nothing else moves it)."""
    deadline = time.monotonic() + timeout
    last = shared_balance(probes, guard, timeout, predicate)
    while time.monotonic() < deadline:
        time.sleep(2.0)
        now = shared_balance(probes, guard, timeout, predicate)
        if now == last:
            return now
        last = now
    raise SmokeFailure(f"the shared balance never settled; last={last}")


def decide_measured(probes, guard, timeout, choice, actor, miss_line=False):
    """decide() with the shared balance settled before and after: the
    decision's record carries what it moved the balance by."""
    before = settled_balance(probes, guard, timeout)
    receipt, seen = decide(probes[0], guard, timeout, choice, actor, before, miss_line)
    charged = receipt["outcome"] == APPLIED and choice != DISMISS and seen["price"]
    after = settled_balance(probes, guard, timeout, (lambda value: value != before) if charged else (lambda value: True))
    return {"actor": actor, "choice": choice, "receipt": receipt, "menu": seen, "change": after - before}


def balance_changes(decisions):
    """(paid, refunded) by the decisions: an applied extension pays exactly its
    menu's price, an applied dismissal costs nothing and may bring back the
    merc's medical deposit (stock's CalculateMedicalDepositRefund), a refused
    decision moves nothing. Raises on anything else."""
    paid = refunded = 0
    for decision in decisions:
        change, price = decision["change"], decision["menu"]["price"]
        if decision["receipt"]["outcome"] != APPLIED:
            if change:
                raise SmokeFailure(f"a refused decision moved the balance by ${change}: {decision['receipt']}")
        elif decision["choice"] == DISMISS:
            if change < 0:
                raise SmokeFailure(f"dismissing merc {decision['actor']} cost ${-change}")
            refunded += change
        elif change != -price:
            raise SmokeFailure(f"merc {decision['actor']}'s extension moved the balance by ${change}, "
                               f"the menu showed ${price}")
        else:
            paid += price
    return paid, refunded


def menu_holds_time(probe, guard, timeout):
    """Stock's AllowedToTimeCompress: while a contract menu shows, the time
    leader's keys (the run key, and Space, the map's time toggle) send no time
    request; Esc then closes the menu."""
    team, middle, _, wait_map = _map()
    deadline = time.monotonic() + timeout
    ui = wait_ui(probe, deadline, guard, lambda v: v["ready"] and not v["time_pending"] and not v["action_pending"])
    before = (ui["time_result"] or {}).get("request_id", 0)
    value = wait_map(probe, guard, deadline, A9, lambda v: v["shown"] and v["team"]["shown"] and v["team"]["count"] > 0 and
                     v["contract"]["state"] == CLOSED, "the leader's list")
    actor = value["team"]["order"][value["team"]["first"]]
    click(probe, guard, deadline, *middle(team.cell(value["team"], team.DEPARTURE_CELL, 0)), "LEFT")
    wait_map(probe, guard, deadline, A9, lambda v: v["contract"]["state"] == MENU and v["contract"]["merc"] == actor and
             v["contract"]["menu"], "the leader's contract menu")
    for key, name in (("SPACE", "Space"), ("PLUS", "+")):
        wait_ui(probe, deadline, guard, lambda v: v["ready"] and not v["time_pending"])
        map_key(probe, guard, deadline, key)
        time.sleep(2)
        after = wait_ui(probe, deadline, guard, lambda v: v["ready"])
        sent = (after["time_result"] or {}).get("request_id", 0)
        if after["time_pending"] or sent != before:
            raise SmokeFailure(f"{name} sent a time request under the open contract menu: {after['time_result']}")
    escape_until(probe, guard, deadline, lambda v: v["contract"]["state"] == CLOSED and not v["contract"]["menu"],
                 "Esc closing the menu")
    return {"actor": actor, "time_receipt": before}


def sleep_click(probes, guard, timeout, actor=None):
    """A click in a merc's sleep column (`actor`, or the first one whose sleep can change) asks the server for stock's SetMercAsleep
    (SetMercAwake for a sleeper) for that merc; an applied answer turns the merc's
    sleep on both lists, a stock refusal leaves it. A merc who is not tired, or too
    tired, gives stock's box instead of a request."""
    team, middle, mouse_at, wait_map = _map()
    probe = probes[0]
    deadline = time.monotonic() + timeout
    value = wait_map(probe, guard, deadline, A9, lambda v: v["shown"] and v["team"]["shown"] and
                     v["contract"]["state"] == CLOSED and
                     any(m["sleep_changeable"] and actor in (None, m["actor"]) for m in v["team"]["members"]),
                     "a merc whose sleep can change")
    listed = value["team"]
    actor = actor or next(actor for actor in listed["order"] if member_of(listed, actor)["sleep_changeable"])
    value, row = listed_row(probe, guard, deadline, actor, f"merc {actor} in the list")
    before = member_of(value["team"], actor)["asleep"]
    spot = middle(team.cell(value["team"], team.SLEEP_CELL, row))
    mouse_at(probe, guard, deadline, spot)
    lit = wait_map(probe, guard, deadline, A9, lambda v: v["team"]["sleep_line"] == v["team"]["first"] + row and
                   v["team"]["rows"][row]["sleep_glow"] and 0 <= v["team"]["drawn_sleep_glow"] <= 10,
                   "the sleep cell's glow under the mouse")
    ui = wait_ui(probe, deadline, guard, lambda v: v["ready"] and v["enabled"] and not v["action_pending"])
    earlier = (ui["action_result"] or {}).get("request_id", 0)
    told = map_boxes(probe, guard, deadline)["answered"]
    code = WAKE if before else REST
    click(probe, guard, deadline, *spot, "LEFT")
    while True:
        done = wait_ui(probe, deadline, guard, lambda v: not v["action_pending"])
        if (done["action_result"] or {}).get("request_id", 0) > earlier:
            break
        boxes = map_boxes(probe, guard, deadline)
        if boxes["answered"] > told:
            return {"actor": actor, "was_asleep": before, "code": code, "glow": lit["team"]["drawn_sleep_glow"],
                    "receipt": {"action": SET_ASSIGNMENT, "decision": packed(actor), "destination": [code, 0],
                                "outcome": NATIVE_REJECTED, "native_detail": ASSIGNMENT_REFUSED, "box": boxes["last_text"]}}
        if time.monotonic() > deadline:
            raise SmokeFailure(f"the sleep click for merc {actor} gave neither a request nor a box")
        time.sleep(0.05)
    receipt = done["action_result"]
    if receipt["action"] != SET_ASSIGNMENT or receipt["decision"] != packed(actor) or receipt["destination"][0] != code:
        raise SmokeFailure(f"the sleep click's receipt does not name merc {actor} and code {code}: {receipt}")
    if receipt["outcome"] == APPLIED:
        for other in probes:
            wait_map(other, guard, deadline, A9, lambda v: v["team"]["shown"] and
                     member_of(v["team"], actor)["asleep"] != before, f"merc {actor}'s sleep turned on both lists")
    elif receipt["outcome"] != NATIVE_REJECTED or receipt["native_detail"] != ASSIGNMENT_REFUSED:
        raise SmokeFailure(f"the sleep click was neither applied nor refused by stock: {receipt}")
    return {"actor": actor, "was_asleep": before, "code": code, "receipt": receipt,
            "glow": lit["team"]["drawn_sleep_glow"]}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("contract probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-contracts-"))
    print(f"Installed contract logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_native_victory_day_seven_contracts", "seeded_native_fixture": True,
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

        # 1. Run the clock to the end of the starter contracts.
        leader, campaigns = run_until_contracts_due(probes, guard, timeout, evidence)
        probes = [_Probe(client) for client in clients]  # fresh request budgets for the decisions
        # 2. The clock is held: world time stands still and running is refused.
        time.sleep(3)
        held = ready_campaigns(probes, guard, time.monotonic() + timeout)
        if (held[0]["world_seconds"] != held[1]["world_seconds"] or held[0]["compression_active"] or
                held[0]["world_seconds"] != campaigns[0]["world_seconds"]):
            raise SmokeFailure(f"the clock is not held at the contract end: {held[0]}")
        outcomes = evidence.setdefault("run_outcomes", [])
        seen = len(outcomes)
        last_time = press_run(probes[leader], guard, 0, evidence)
        if len(outcomes) > seen and outcomes[-1] != TIME_NATIVE_BLOCKED:
            raise SmokeFailure(f"running time across an ended contract must be refused: {outcomes[-1]}")
        time.sleep(2)
        still = ready_campaigns(probes, guard, time.monotonic() + timeout)
        if still[0]["world_seconds"] != held[0]["world_seconds"]:
            raise SmokeFailure("the clock moved while contracts awaited a decision")
        if TIME_NATIVE_BLOCKED not in outcomes:
            raise SmokeFailure("no run request was ever refused while the contracts were due")
        evidence["held_world_seconds"] = held[0]["world_seconds"]

        # 3. Decide every ended contract through the Screen.
        economy = paired_query(probes, "ECONOMY", "economy", time.monotonic() + timeout, guard)[0]
        decisions = []
        while True:
            campaigns = ready_campaigns(probes, guard, time.monotonic() + timeout)
            if not campaigns[0]["contracts_due"]:
                break
            if len(decisions) > 12:
                raise SmokeFailure("contracts kept ending while being decided")
            choice = next_choice(decisions)
            actor = next_due(probes[0], guard, timeout)
            if actor is None:
                raise SmokeFailure("the server holds the clock for ended contracts the roster does not show")
            decisions.append(decide_measured(probes, guard, timeout, choice, actor, args.miss_line))
            receipt = decisions[-1]["receipt"]
            if receipt["outcome"] == NATIVE_REJECTED and receipt["native_detail"] == MERC_REFUSES and choice != DISMISS:
                # Stock WillMercRenew said no (morale, a hated or dismissed
                # teammate...): such a merc leaves, so the players dismiss it.
                time.sleep(1.0)
                decisions.append(dict(decide_measured(probes, guard, timeout, DISMISS, actor), after_refusal=True))
                receipt = decisions[-1]["receipt"]
            if receipt["outcome"] != APPLIED:
                raise SmokeFailure(f"a contract decision was not applied: {receipt}")
            time.sleep(1.0)
        evidence["decisions"] = decisions
        # 4. Their effects on both replicas.
        after_economy = paired_query(probes, "ECONOMY", "economy", time.monotonic() + timeout, guard)
        applied = [d for d in decisions if d["receipt"]["outcome"] == APPLIED]
        week = next((d["actor"] for d in applied if d["choice"] == ONE_WEEK), None)
        if week is None or not any(d["choice"] == DISMISS for d in applied):
            raise SmokeFailure(f"no merc took the week extension, or none was dismissed: {decisions}")
        before_row, after_row = roster_row(economy, week), roster_row(after_economy[0], week)
        if not before_row or not after_row or after_row["contract_end_minutes"] < before_row["contract_end_minutes"] + 6 * 1440:
            raise SmokeFailure(f"the week extension did not move the contract end: {before_row} -> {after_row}")
        for dismissed in (d["actor"] for d in applied if d["choice"] == DISMISS):
            if any(roster_row(value, dismissed) for value in after_economy):
                raise SmokeFailure(f"dismissed merc {dismissed} is still on a replicated roster")
        # Each extension paid exactly the price its menu showed; a dismissal
        # cost nothing (stock refunds a medical deposit when the merc leaves).
        evidence["paid"], evidence["refunded"] = balance_changes(decisions)
        # 5. Stock's sleep column.
        evidence["sleep"] = sleep_click(probes, guard, timeout)
        # 6. With nothing left to decide the clock may run again, but not while
        # a contract menu shows (the client itself refuses time requests while
        # contracts are due, so the menu's hold is only visible now).
        evidence["menu_holds_time"] = menu_holds_time(probes[leader], guard, timeout)
        # With nothing left to decide and the menu closed the clock runs again.
        press_run(probes[leader], guard, last_time, evidence)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            moving = ready_campaigns(probes, guard, deadline)
            if moving[0]["world_seconds"] > evidence["held_world_seconds"]:
                break
            time.sleep(0.3)
        else:
            raise SmokeFailure("the clock did not run again after every contract was decided")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: the starter contracts ended on day {evidence['due_at_world_seconds'] // 86400 + 1} and held the clock; "
              f"through stock's contract menu one merc was extended a week, one dismissed after stock's "
              f"\"Are you sure?\" and the rest decided ({[d['choice'] for d in decisions]}), "
              f"${evidence['paid']} was paid from the shared balance (each extension its menu's price) and "
              f"${evidence['refunded']} of medical deposit came back; a click in merc {evidence['sleep']['actor']}'s "
              f"sleep column was {'applied' if evidence['sleep']['receipt']['outcome'] == APPLIED else 'refused by stock'}; "
              f"the leader's run key and Space sent nothing under an open contract menu, "
              f"and with the menu closed the clock ran again.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed contracts failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "contract-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
