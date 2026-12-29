#!/usr/bin/env python3
"""Installed wall 2: two squads on their way to the same enemy sector.

Two clients win the starter battle (seeded) and return to the map. The test
host splits the A9 squad in two and puts an army garrison in B9. The players do
the rest: the non-leader orders the first squad from A9 into B9 (stock's mouse
plot), the leader runs the clock for about ten game minutes, the non-leader
picks a merc of the second squad in the team list and orders that squad there
too. When the first squad arrives, stock asks "Do you want to coordinate a
simultaneous arrival?" in its YES/NO box on both clients. Before this slice
nobody could answer it and the campaign never moved again.

  --answer together  YES: the first squad waits on the road; both squads arrive
                     at the second one's minute and fight together, with no
                     second question. --resume-while-waiting also stops both
                     clients and the server while it waits and goes on from that
                     checkpoint. --overdue first moves the clock three minutes past
                     the squads' arrival without running events, as stock's
                     auto-bandage does at its end: the stop saves the arrival
                     overdue, the resumed server must take it, and both squads
                     arrive at the first tick once the leader runs the clock.
  --answer alone     NO: the first squad's battle starts at once, without the
                     question about the militia next door (stock asks none after
                     NO). The second squad walks into the won sector later, with
                     no question left.

  --ambush           The army lies in wait in B9 (stock's own auto-ambush
                     switch): the battle opens on the enemy's turn. The players
                     pass the interrupts they are granted until it is theirs.

  --resume-while-asked  Both clients and the server stop while the question is
                     open; the resumed server asks the same one again (6.5).

The battle is entered and won (seeded victory), everyone returns to the map and
the stop's checkpoint must be clean.

Seeded fixture; queued Screen input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_battle_windows import place_squads
from full_engine_coop_installed_campaign import (
    apply_time, checkpoint_record, group_with_id, may_order, order_travel, press_battle, qualification_guard, query,
    require_applied, validate_ui, wait_shared, wait_ui,
)
from full_engine_coop_installed_contracts import skip_scene
from full_engine_coop_installed_exit_grid import (
    battle_view, second_wave, seed_victory, tactical_counts, wait_count, wait_players_turn, wait_tactical,
)
from full_engine_coop_installed_map_team import NAME_CELL, cell
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
TIME_PAUSE, TIME_FIVE_MINUTES, TIME_SIXTY_MINUTES = 1, 2, 4
TOGETHER, ALONE = 24, 25
COORDINATE, BATTLE = 2, 3
AMBUSHES = (3, 11)  # ENEMY_AMBUSH_CODE, and the one a good squad leader may deploy in
STAGE_PENDING, STAGE_PREPARED, STAGE_REINFORCEMENTS = 1, 2, 3
MINUTES_APART = 10
QUESTION = ("Enemies have been detected in sector B9 and another squad is about to arrive."
            "  Do you want to coordinate a simultaneous arrival?")
SEEDED = re.compile(
    r"\[co-op entry test\] coordination seeded: mode=(?P<mode>\w+); first=(?P<first>\d+):(?P<first_inc>\d+) "
    r"\((?P<first_mercs>\d+) mercs\); second=(?P<second>\d+):(?P<second_inc>\d+) \((?P<second_mercs>\d+) mercs\); "
    r"militia_a9=(?P<militia>\d+); enemies_b9=(?P<enemies>\d+); minute=(?P<minute>\d+)")
PLANNED = re.compile(
    r"\[dedicated\] coordinated arrival planned: id=(?P<id>\d+); sector=(?P<x>\d+),(?P<y>\d+); group=(?P<slot>\d+):(?P<inc>\d+); "
    r"mercs=(?P<mercs>\d+); from=(?P<from_x>\d+),(?P<from_y>\d+); others=(?P<others>\d+); minute=(?P<minute>\d+); now=(?P<now>\d+)")
DECLINED = re.compile(
    r"\[dedicated\] coordinated arrival declined: id=(?P<id>\d+); sector=(?P<x>\d+),(?P<y>\d+); group=(?P<slot>\d+):(?P<inc>\d+); "
    r"battle=(?P<battle>\d+)")
ASKED_AGAIN = "[dedicated] resumed with 1 arrival decision(s) the players still owe: kind=1;"
ROAD_OVERDUE = re.compile(r"\[co-op entry test\] road arrival overdue: groups=(?P<groups>\d+); arrival=(?P<arrival>\d+); "
                          r"minute=(?P<before>\d+)->(?P<after>\d+)")
ASKED = re.compile(r"\[dedicated\] campaign arrival decision pending: id=(?P<id>\d+); kind=(?P<kind>[\w-]+);")
FAILURE_MARKERS = ("coordinated arrival could not be scheduled", "declined coordination left no battle",
                   "[dedicated] final co-op checkpoint failed", "[dedicated] fatal game-loop exception",
                   "co-op runtime failed")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--answer", choices=("together", "alone"), default="together")
    parser.add_argument("--resume-while-waiting", action="store_true",
                        help="together only: stop everything while the first squad waits, then resume")
    parser.add_argument("--resume-while-asked", action="store_true",
                        help="stop everything while the question is open, then resume and answer it")
    parser.add_argument("--overdue", action="store_true",
                        help="with --resume-while-waiting: the clock jumps past the squads' arrival before the stop")
    parser.add_argument("--ambush", action="store_true", help="the B9 battle opens as an ambush")
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.resume_while_waiting and args.answer != "together":
        parser.error("--resume-while-waiting needs --answer together: only YES makes a squad wait")
    if args.resume_while_waiting and args.resume_while_asked:
        parser.error("one stop per run: while waiting or while asked")
    if args.overdue and not args.resume_while_waiting:
        parser.error("--overdue needs --resume-while-waiting")
    return args


def records(pattern, text):
    """Every match of `pattern` in `text`, its numbers as ints."""
    return [{key: int(value) if value.isdigit() else value for key, value in match.groupdict().items()}
            for match in pattern.finditer(text)]


def question_shown(box):
    """The client drew stock's question: its exact text with YES and NO, and no menu message of its own."""
    return (isinstance(box, dict) and box.get("text") == QUESTION and box.get("message_shown") is True and
            not box.get("message") and box.get("button_count") == 2 and [box.get("label"), box.get("label_no")] == ["YES", "NO"])


def waiting_problems(group, arrival_minute):
    """What is wrong with the first squad while it waits for the second (empty when it holds)."""
    problems = []
    if not group["between"] or (group["x"], group["y"], group["z"]) != (9, 1, 0) or (group["next_x"], group["next_y"]) != (9, 2):
        problems.append("the first squad is not on the road from A9 to B9")
    if group["arrival_minutes"] != arrival_minute:
        problems.append(f"it arrives at minute {group['arrival_minutes']}, not at the second squad's {arrival_minute}")
    if group["traverse_minutes"]:
        problems.append(f"waiting counts {group['traverse_minutes']} travel minutes")
    return problems


def answer_problems(answer, text, earlier="", asked_again=None):
    """What the server log says is wrong with one answer (empty when it holds). `earlier` is the log of
    the server from before a resume. `asked_again` is the first squad's new [slot, incarnation] when the
    resumed server had to ask the question a second time."""
    whole = earlier + text
    problems = [f"server log has {marker!r}" for marker in FAILURE_MARKERS if marker in whole]
    seeded, planned, declined, asked = (records(pattern, whole) for pattern in (SEEDED, PLANNED, DECLINED, ASKED))
    if len(seeded) != 1:
        return problems + [f"expected one seeded campaign, found {len(seeded)}"]
    kinds = [row["kind"] for row in asked]
    if kinds.count("coordinate-attack") != (2 if asked_again else 1):
        problems.append(f"the question was asked {kinds.count('coordinate-attack')} times")
    if kinds.count("battle") != 1:
        problems.append(f"expected one battle, found {kinds.count('battle')}")
    if answer == "together":
        if len(planned) != 1 or declined:
            return problems + [f"expected one planned arrival: {planned} {declined}"]
        plan = planned[0]
        squad = asked_again or (seeded[0]["first"], seeded[0]["first_inc"])
        if (plan["slot"], plan["inc"], plan["mercs"]) != (*squad, seeded[0]["first_mercs"]):
            problems.append(f"the plan is not for the first squad: {plan}")
        if plan["others"] != 1 or plan["minute"] <= plan["now"]:
            problems.append(f"the plan waits for nobody: {plan}")
    else:
        if len(declined) != 1 or planned:
            return problems + [f"expected one declined coordination: {planned} {declined}"]
        if declined[0]["battle"] <= declined[0]["id"]:
            problems.append("the battle did not follow the question")
        if not seeded[0]["militia"]:
            problems.append("no militia stood next door, so the missing question proves nothing")
        if "militia reinforcement decision required" in whole:
            problems.append("NO asked about the militia next door, which stock does not")
    return problems


def choose_squad(probe, identity, deadline, guard):
    """A left click on a merc of squad `identity` in the team list (S2a), the way a player picks a squad."""
    while time.monotonic() < deadline:
        ui = query(probe, "CAMPAIGN_UI", "campaign_ui", deadline, guard)
        if validate_ui(ui) and ui["ready"] and ui["selected"] == identity:
            return ui
        groups = query(probe, "GROUPS", "groups", deadline, guard)
        members = [[member["slot"], member["inc"]] for group in groups.get("groups", [])
                   if [group["slot"], group["inc"]] == identity for member in group["members"]]
        reply = probe.receive(probe.send("MAP", 9, 1), ("map", "error"), deadline, guard)
        team = reply.get("team") or {}
        rows = [row for row, actor in enumerate(team.get("order", [])) if list(actor) in members]
        if not members or not rows or len(team.get("cells", [])) < 2:
            time.sleep(0.2)
            continue
        x, y, width, height = cell(team, NAME_CELL, rows[0])
        point = [x + width // 2, y + height // 2]
        clicked = probe.receive(probe.send("CLICK", *point, "LEFT"), ("click", "error"), deadline, guard)
        if clicked.get("kind") != "click" or not clicked.get("queued"):
            raise SmokeFailure(f"the team list click at {point} was not queued: {clicked}")
        time.sleep(0.4)
    raise SmokeFailure(f"the team list never selected squad {identity}")


def coordination_box(probe, guard, deadline, within=20):
    """Stock's question as the client last drew it."""
    until = min(deadline, time.monotonic() + within)
    seen = None
    while time.monotonic() < until:
        reply = probe.receive(probe.send("MAP", 9, 2), ("map", "error"), deadline, guard)
        seen = reply.get("assign")
        if question_shown(seen):
            return seen
        time.sleep(0.1)
    raise SmokeFailure(f"stock's coordination question never showed with YES and NO: {seen}")


def answer_question(probe, ui, yes, deadline, guard):
    """A left click on the question's YES or NO; returns the click's evidence and the Screen view it answered."""
    shown = coordination_box(probe, guard, deadline)
    fresh = query(probe, "CAMPAIGN_UI", "campaign_ui", deadline, guard)
    if (not validate_ui(fresh) or not fresh["enabled"] or fresh["action_pending"] or fresh["time_pending"] or
            any(fresh[field] != ui[field] for field in ("session", "decision"))):
        raise SmokeFailure("the strategic Screen changed before the coordination question's click")
    x, y, width, height = shown["button" if yes else "button_no"]
    point = [x + width // 2, y + height // 2]
    reply = probe.receive(probe.send("CLICK", *point, "LEFT"), ("click", "error"), deadline, guard)
    if reply.get("kind") != "click" or not reply.get("queued"):
        raise SmokeFailure(f"the coordination question's click at {point} was not queued: {reply}")
    return {"text": shown["text"], "point": point, "answer": "yes" if yes else "no", "ui": fresh}


def leader_of(probes, guard, timeout):
    snapshot = wait_shared(probes, guard, timeout, lambda value: value["campaign"][0]["phase"] == 2)
    return next(index for index, value in enumerate(snapshot["campaign"]) if value["local_leader"])


def send_squad(probes, player, identity, timeout, guard):
    """Picks the squad in the team list and orders it from A9 to B9 with stock's mouse plot. The other player does it
    when all its mercs are theirs."""
    deadline = time.monotonic() + timeout
    probe = probes[may_order(probes, identity, player, deadline, guard)]
    chosen = choose_squad(probe, identity, deadline, guard)
    ui = wait_ui(probe, deadline, guard, lambda value: value["ready"] and value["enabled"] and value["selected"] == identity and
                 not value["action_pending"] and not value["time_pending"] and not value["decision"])
    return order_travel(probe, ui if ui else chosen, [9, 1], [9, 2], deadline, guard)[0]


def on_the_road(identity):
    return lambda snapshot: group_with_id(snapshot, identity)["between"]


def talking(text):
    """The server's last word on native dialogue: a merc is still saying a line."""
    said = re.findall(r"^\[co-op talk test\] panel=\d dialogue=(\d) queue-empty=(\d)", text, re.MULTILINE)
    return bool(said) and said[-1] != ("0", "1")


def wait_quiet(server, guard, timeout):
    """Waits until no merc talks: the server refuses its stop save while one does (a known limit, not this slice's)."""
    deadline = time.monotonic() + timeout
    while talking(log_text(server)):
        guard()
        if time.monotonic() > deadline:
            raise SmokeFailure("a merc's line never ended on the server")
        time.sleep(0.2)


def clock_stopped(campaign):
    """Stock stopped the clock and nothing holds it: no pause, no lock, no decision."""
    return not (campaign["compression_active"] or campaign["paused"] or campaign["pause_locked"] or
                campaign["arrival"]["decision"])


def walk_in(probes, identity, guard, timeout, evidence):
    """Runs the clock until squad `identity` stands in the won sector; returns the time leader. The battle
    was the campaign's first, so stock's Meanwhile scene comes on the way: a player skips it. A wounded
    merc's death on the way stops the clock, as in stock: the leader starts it again. A question about
    this arrival fails the run."""
    deadline = time.monotonic() + timeout
    leader = leader_of(probes, guard, timeout)
    apply_time(probes[leader], TIME_FIVE_MINUTES, deadline, guard)
    while time.monotonic() < deadline:
        if skip_scene(probes, guard, timeout, evidence):
            apply_time(probes[leader], TIME_FIVE_MINUTES, deadline, guard)
        snapshot = wait_shared(probes, guard, timeout, lambda value: True)
        arrival = snapshot["campaign"][0]["arrival"]
        if arrival["decision"]:
            raise SmokeFailure(f"the second squad's arrival asked again: {arrival}")
        if not on_the_road(identity)(snapshot):
            return leader
        if clock_stopped(snapshot["campaign"][0]):
            apply_time(probes[leader], TIME_FIVE_MINUTES, deadline, guard)
            evidence["clock_restarts"] = evidence.get("clock_restarts", 0) + 1
        time.sleep(0.2)
    raise SmokeFailure("the second squad never reached the won sector")


def stop_and_resume(supervisor, server, clients, run, fixture, client_exe, environment, timeout, first, second):
    """Clients and server are stopped and started again from the stop's save of the map: the save's record, the new
    server, clients, guard, probes and leader, and both squads' new identities (their slots stay)."""
    for client in clients:
        supervisor.stop(client, expected_exit=0, timeout_seconds=30)
    supervisor.stop(server, expected_exit=0, timeout_seconds=120)
    held = checkpoint_record(run / "server-state")
    if held["save_header"]["world_loaded"]:
        raise SmokeFailure(f"the stop saved a loaded sector: {held}")
    port = free_loopback_port()
    server = supervisor.start("server-resumed", server_command(fixture, run / "server-state", port, "resume"),
                              run / "server", dict(environment, JA2_COOP_ENTRY_TEST_MODE="resumed-victory"))
    wait_for_marker(server, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{port}", timeout)
    clients = [supervisor.start(f"{name}-resumed", client_command(client_exe, run / f"{name}-state", port),
                                run / name, environment, driven=True) for name in ("client-a", "client-b")]
    wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER)], timeout)
    guard = qualification_guard(server, clients, planned_reconnects=1)
    probes = [_Probe(client) for client in clients]
    leader = leader_of(probes, guard, timeout)
    resumed = wait_shared(probes, guard, timeout, lambda snapshot: len(snapshot["groups"][0]["groups"]) >= 2)
    first, second = ([[group["slot"], group["inc"]] for group in resumed["groups"][0]["groups"]
                      if group["slot"] == identity[0]][0] for identity in (first, second))
    return held, server, clients, guard, probes, leader, first, second


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the coordination probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    yes = args.answer == "together"
    variant = args.answer + ("-resume" if args.resume_while_waiting else "-asked-again" if args.resume_while_asked else "") + \
        ("-overdue" if args.overdue else "") + ("-ambush" if args.ambush else "")
    run = Path(tempfile.mkdtemp(prefix=f"ja2-coop-coordination-{variant}-"))
    print(f"Installed coordination ({variant}) logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": f"two_squads_to_one_enemy_sector_{variant}", "answer": args.answer,
                "seeded_native_fixture": True, "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    seeds = {"JA2_COOP_ENTRY_COORDINATION": args.answer, **({"JA2_COOP_ENTRY_AMBUSH": "1"} if args.ambush else {}),
             **({"JA2_COOP_ENTRY_ROAD_OVERDUE": "1"} if args.overdue else {})}
    timeout = args.timeout_seconds
    server = None
    earlier = ""
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory", **seeds))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients, planned_reconnects=2)
        probes = [_Probe(client) for client in clients]

        def secure(name, previous):
            # Stock sends troops from next door at once when the last enemy falls and the army knows of
            # the mercs: that second wave is a new fight in the same world, and is won the same way.
            deadline, trail, waves = time.monotonic() + timeout, [], []
            evidence.setdefault("after_victory", []).append({"waves": waves, "trail": trail})
            secured = lambda: [value for value in _secured_marker_sectors(server) if value > previous]
            while not secured():
                states = _states(probes, deadline, guard)
                view = battle_view(states[0])
                if not trail or {**trail[-1], "at": 0} != {**view, "at": 0}:
                    trail.append(dict(view, at=round(timeout - (deadline - time.monotonic()), 1)))
                if not waves or (second_wave(states, waves[-1]["turn_serial"]) and not secured()):
                    states = wait_players_turn(probes, guard, timeout, evidence)
                    waves.append(seed_victory(run / "server", states, f"{name}.{len(waves) + 1}"))
                if time.monotonic() > deadline:
                    raise SmokeFailure(f"the seeded victory never secured the sector ({len(waves)} waves)")
                time.sleep(0.2)

        secure(1, 0)
        evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)
        wait_count(server, CHECKPOINT_MARKER, 1, timeout)
        wait_for_marker(server, "[co-op entry test] coordination seeded", timeout)
        probes = [_Probe(client) for client in clients]
        [seeded] = records(SEEDED, log_text(server))
        evidence["seeded"] = seeded
        first, second = [seeded["first"], seeded["first_inc"]], [seeded["second"], seeded["second_inc"]]

        # 1. The non-leader sends both squads to B9, about ten game minutes apart.
        leader = leader_of(probes, guard, timeout)
        follower = 1 - leader
        wait_shared(probes, guard, timeout, lambda snapshot: len(snapshot["groups"][0]["groups"]) >= 2)
        evidence["first_order"] = send_squad(probes, follower, first, timeout, guard)
        gone = wait_shared(probes, guard, timeout, on_the_road(first))
        left = gone["campaign"][0]["world_seconds"]
        apply_time(probes[leader], TIME_FIVE_MINUTES, time.monotonic() + timeout, guard)
        wait_shared(probes, guard, timeout,
                    lambda snapshot: snapshot["campaign"][0]["world_seconds"] >= left + MINUTES_APART * 60)
        apply_time(probes[leader], TIME_PAUSE, time.monotonic() + timeout, guard)
        evidence["second_order"] = send_squad(probes, follower, second, timeout, guard)
        both = wait_shared(probes, guard, timeout, lambda snapshot: on_the_road(first)(snapshot) and on_the_road(second)(snapshot))
        minutes = [group_with_id(both, identity)["arrival_minutes"] for identity in (first, second)]
        evidence["arrival_minutes"] = minutes
        if minutes[1] <= minutes[0]:
            raise SmokeFailure(f"the second squad does not arrive later: {minutes}")
        print(f"Both squads are on their way to B9 (minutes {minutes[0]} and {minutes[1]}).", flush=True)

        # 2. The first one arrives: both clients show stock's question.
        apply_time(probes[leader], TIME_SIXTY_MINUTES, time.monotonic() + timeout, guard)
        asking = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["arrival"]["decision"])
        arrival = asking["campaign"][0]["arrival"]
        evidence["asking"] = arrival
        if (arrival["kind"], arrival["stage"], arrival["x"], arrival["y"]) != (COORDINATE, STAGE_PENDING, 9, 2):
            raise SmokeFailure(f"the first squad's arrival did not ask the coordination question: {arrival}")
        if asking["campaign"][0]["world_seconds"] != minutes[0] * 60:
            raise SmokeFailure("the question did not come at the first squad's minute")
        deadline = time.monotonic() + timeout
        for probe in probes:
            coordination_box(probe, guard, deadline)
        print("The first squad reached B9; both clients show stock's question.", flush=True)

        if args.resume_while_asked:
            # The question waits for the next evening (6.5).
            boxes = [coordination_box(probe, guard, deadline)["text"] for probe in probes]
            earlier = log_text(server)
            held, server, clients, guard, probes, leader, first, second = stop_and_resume(
                supervisor, server, clients, run, fixture, client_exe, environment, timeout, first, second)
            follower = 1 - leader
            evidence["checkpoint_while_asked"] = held
            wait_for_marker(server, ASKED_AGAIN, timeout)
            again = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["arrival"]["decision"])
            deadline = time.monotonic() + timeout
            asked = {key: value for key, value in arrival.items() if key != "decision"}
            arrival = again["campaign"][0]["arrival"]
            if ({key: value for key, value in arrival.items() if key != "decision"} != asked or
                    again["campaign"][0]["world_seconds"] != minutes[0] * 60 or not on_the_road(second)(again) or
                    [coordination_box(probe, guard, deadline)["text"] for probe in probes] != boxes):
                raise SmokeFailure(f"the resumed server asks something else: {asked} {again['campaign'][0]}")
            print("Resumed: both clients show the same question again.", flush=True)

        # 3. The non-leader answers it.
        decision = arrival["decision"]
        ui = wait_ui(probes[follower], deadline, guard,
                     lambda value: value["ready"] and value["enabled"] and value["decision"] == decision)
        before = (ui["action_result"] or {}).get("request_id", 0)
        clicked = answer_question(probes[follower], ui, yes, deadline, guard)
        evidence["question"] = {key: clicked[key] for key in ("text", "point", "answer")}
        answered = wait_ui(probes[follower], deadline, guard,
                           lambda value: not value["action_pending"] and value["action_result"] is not None and
                           value["action_result"]["request_id"] > before)
        require_applied(answered["action_result"], clicked["ui"], TOGETHER if yes else ALONE, decision=decision)
        evidence["answer_receipt"] = answered["action_result"]

        if yes:
            # 4a. The first squad waits on the road for the second.
            waiting = wait_shared(probes, guard, timeout, lambda snapshot: not snapshot["campaign"][0]["arrival"]["decision"] and
                                  on_the_road(first)(snapshot))
            problems = waiting_problems(group_with_id(waiting, first), minutes[1])
            if problems or group_with_id(waiting, second)["arrival_minutes"] != minutes[1]:
                raise SmokeFailure("; ".join(problems) or "the second squad's arrival moved")
            evidence["waiting"] = [group_with_id(waiting, identity) for identity in (first, second)]
            print(f"YES: the first squad waits on the road until minute {minutes[1]}.", flush=True)
            if args.resume_while_waiting:
                if args.overdue:
                    deadline = time.monotonic() + timeout
                    while not records(ROAD_OVERDUE, log_text(server)):
                        guard()
                        if time.monotonic() > deadline:
                            raise SmokeFailure("the test host never moved the clock past the squads' arrival")
                        time.sleep(0.2)
                    overdue = evidence["overdue"] = records(ROAD_OVERDUE, log_text(server))[0]
                    if overdue["groups"] != 2 or overdue["arrival"] != minutes[1] or overdue["after"] <= minutes[1]:
                        raise SmokeFailure(f"the clock did not move past the two squads' arrival: {overdue}")
                earlier = log_text(server)
                held, server, clients, guard, probes, leader, first, second = stop_and_resume(
                    supervisor, server, clients, run, fixture, client_exe, environment, timeout, first, second)
                follower = 1 - leader
                evidence["checkpoint_while_waiting"] = held
                if (held["world_minutes"] <= minutes[1]) if args.overdue else \
                        not minutes[0] <= held["world_minutes"] < minutes[1]:
                    raise SmokeFailure(f"the stop's checkpoint does not hold the "
                                       f"{'overdue' if args.overdue else 'waiting'} squad: {held}")
                resumed = wait_shared(probes, guard, timeout, lambda snapshot: len(snapshot["groups"][0]["groups"]) >= 2)
                problems = waiting_problems(group_with_id(resumed, first), minutes[1])
                if problems:
                    raise SmokeFailure("after the resume: " + "; ".join(problems))
                print("Resumed: the first squad still waits for the second's minute.", flush=True)
            apply_time(probes[leader], TIME_FIVE_MINUTES, time.monotonic() + timeout, guard)
        # 4. The battle: both squads after YES, the first alone after NO.
        prepared = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["arrival"]["decision"] and
                               snapshot["campaign"][0]["arrival"]["kind"] == BATTLE and
                               snapshot["campaign"][0]["arrival"]["stage"] >= STAGE_PREPARED)
        arrival = prepared["campaign"][0]["arrival"]
        evidence["battle"] = arrival
        if args.ambush and arrival["encounter"] not in AMBUSHES:
            raise SmokeFailure(f"the army did not ambush the squads: {arrival}")
        mercs = seeded["first_mercs"] + (seeded["second_mercs"] if yes else 0)
        if (arrival["stage"], arrival["x"], arrival["y"], arrival["involved"]) != (STAGE_PREPARED, 9, 2, mercs) or not arrival["native_enter"]:
            raise SmokeFailure(f"the B9 battle is not prepared for {mercs} mercs: {arrival}")
        expected = minutes[1] if yes else minutes[0]
        if args.overdue:
            # Behind the clock when saved: both squads arrive at the first tick after the resume.
            after = evidence["overdue"]["after"]
            if not after * 60 <= prepared["campaign"][0]["world_seconds"] <= (after + 5) * 60:
                raise SmokeFailure(f"the overdue squads did not arrive at the first tick after minute {after}: "
                                   f"{prepared['campaign'][0]['world_seconds']}")
        elif prepared["campaign"][0]["world_seconds"] != expected * 60:
            raise SmokeFailure(f"the battle is not at minute {expected}: {prepared['campaign'][0]['world_seconds']}")
        squads = [group_with_id(prepared, identity) for identity in (first, second)]
        if squads[0]["between"] or squads[1]["between"] is yes:
            raise SmokeFailure(f"the wrong squads stand in B9: {squads}")
        print(f"{'Both squads' if yes else 'The first squad'} stand{'' if yes else 's'} in B9 with the battle prepared.", flush=True)

        # 5. Enter and win it, and go back to the map.
        previous = max(_secured_marker_sectors(server), default=0)
        counts = tactical_counts(server, clients)
        deadline = time.monotonic() + timeout
        entry = wait_ui(probes[follower], deadline, guard,
                        lambda value: value["ready"] and value["enabled"] and value["decision"] == arrival["decision"])
        press_battle(probes[follower], entry, "go_to_sector", deadline, guard)
        if arrival["native_placement"]:
            evidence["placement"] = place_squads(probes, guard, timeout)
        wait_tactical(server, clients, counts, timeout)
        probes = [_Probe(client) for client in clients]
        checkpoints = log_text(server).count(CHECKPOINT_MARKER)
        secure(2, previous)
        evidence["second_return"] = return_from_secured_sector(probes, guard, server, timeout, previous=previous)
        wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
        probes = [_Probe(client) for client in clients]
        if not yes:
            # 6. The second squad walks into the won sector: no question is left.
            leader = walk_in(probes, second, guard, timeout, evidence)
            apply_time(probes[leader], TIME_PAUSE, time.monotonic() + timeout, guard)
        settled = wait_shared(probes, guard, timeout, lambda snapshot: all(
            (group["x"], group["y"], group["between"]) == (9, 2, False)
            for group in (group_with_id(snapshot, identity) for identity in (first, second))))
        evidence["settled"] = settled["groups"][0]
        wait_quiet(server, guard, timeout)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        final = checkpoint_record(run / "server-state")
        evidence["final_checkpoint"] = final
        if final["save_header"]["world_loaded"] or final["world_minutes"] < minutes[1 if not yes else 0]:
            raise SmokeFailure(f"the stop's checkpoint does not hold the finished campaign: {final}")
        problems = answer_problems(args.answer, log_text(server), earlier, first if args.resume_while_asked else None)
        evidence["problems"] = problems
        if problems:
            raise SmokeFailure("; ".join(problems))
        evidence["passed"] = True
        print(f"PASS ({variant}): stock's question came at minute {minutes[0]}; {'YES' if yes else 'NO'} "
              f"{'made both squads arrive at minute ' + str(minutes[1]) if yes else 'started the first squad alone, without the militia question'}; "
              f"{mercs} mercs entered B9.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = f"{type(error).__name__}: {error}"
        if server is not None:
            evidence["server_exit"] = server.process.poll()
            evidence["server_tail"] = log_text(server).splitlines()[-15:]
        print(f"Installed coordination ({variant}) failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "coordination-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")
        print(f"evidence: {run / 'coordination-evidence.json'}", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
