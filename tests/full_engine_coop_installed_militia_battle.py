#!/usr/bin/env python3
"""Installed militia battle: the server autoresolves an army attack on a
sector that only militia defend, in the autoresolve window of both players.

Two clients win the starter battle (seeded) and return to the map. The test
host then makes B9 a player-held wilderness sector defended only by militia
(12 elites for --outcome held, one green for --outcome defeated) and sends an
army group from C9 to attack it. The time leader runs the clock; when the group
arrives both players see stock's autoresolve window, and time stands still. The
non-leader lets the battle run to its end (Finish) and presses Done, and the clock
runs again. A town that is lost with it is told in stock's box, which the
non-leader answers.

With --outcome army a hundred soldiers come: one group attacks, and four next door join
in. A loaded sector has places for 64 a side, and the server crashed when it looked for
a 65th.
With --outcome town-taken nobody defends the town: there is only the box. With
--with-scene a cutaway scene comes due in the same minute. The players see and skip the
scene first, as in stock, and then get the notice. Both at once used to stop the server.
With --outcome mercs-killed, mercs-captured or mercs-held one or two of the
players' mercs lie unconscious in B9 instead (the last case with militia): stock
sends that battle to autoresolve too. The mercs must die, become prisoners or
stay, and the campaign must save and resume afterwards.
With mercs-arrive it is the merc who comes: they pass out on the road from A9 and
reach the garrison of B9.
Seeded fixture; queued Screen input, not physical OS input or painted pixels.
"""
import argparse
from copy import deepcopy
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_battle_notice import KEY_ENTER, OK_LABEL, scope, send_key, validate as validate_notice
from full_engine_coop_installed_battle_windows import finish_autoresolve, window
from full_engine_coop_installed_campaign import (
    checkpoint_record, paired_query, qualification_guard, query, validate_action_result, validate_ui, wait_campaign_box,
)
from full_engine_coop_installed_contracts import press_run, ready_campaigns, skip_scene
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_meanwhile import skip_first_battle, validate as validate_scene
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_secured_stop import halt
from full_engine_coop_installed_use_item import lines, message_log

ROOT = Path(__file__).resolve().parents[1]
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
SEEDED_MARKER = "[co-op entry test] militia attack seeded"
RESOLVED = re.compile(r"\[dedicated\] militia battle autoresolved: sector=(\d+),(\d+); outcome=(held|defeated|captured); militia=(\d+); "
                      r"militia_lost=(\d+); enemies=(\d+); enemies_killed=(\d+); battle_seconds=(\d+); sector_lost=(\d); "
                      r"mercs=(\d+); mercs_killed=(\d+)")
MERC = re.compile(r"\[co-op entry test\] unconscious merc (\d+):(\d+): life=(-?\d+); dead=(\d); prisoner=(\d); sector=(\d+),(\d+)")
RESUMED = "[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:"
CONTROL = re.compile(r"\[co-op entry test\] militia target enemy-controlled=(\d); message-box=(\d)")
STOP_MARKERS = ("[dedicated] stop: the server closes the open battle notice",
                "[dedicated] stop requested with a box open; waiting until it is closed",
                "[dedicated] stop: nobody talks any more; stopping")
STOP_FAILED = "[dedicated] final co-op checkpoint failed:"
FLOWERS_PENDING = re.compile(r"native meanwhile pending: id=\d+; scene=9; time=(\d+)")
ACKNOWLEDGED_MARKER = "[dedicated] militia battle notice acknowledged"
PROMOTION_ANSWERED = re.compile(r"\[dedicated\] native prompt answered OK \(map notice\): (.*)")
ARMY = 100
HELD_OUTCOMES = ("held", "promoted", "held-loaded", "mercs-held")
MERC_OUTCOMES = {"mercs-killed": 1, "mercs-captured": 2, "mercs-held": 1, "mercs-arrive": 1}
KILLED_OUTCOMES = ("mercs-killed", "mercs-arrive")
MAP_RETURN_MARKER = "[dedicated] a campaign decision needs the map; returning to the strategic map"
MILITIA_HELD, MILITIA_DEFEATED, SECTOR_LOST, MERCS_KILLED, MERCS_CAPTURED = 5, 6, 7, 8, 9
ACKNOWLEDGE_BATTLE_NOTICE = 9
TIME_APPLIED, TIME_NATIVE_BLOCKED = 1, 5


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--outcome", choices=("held", "promoted", "held-loaded", "defeated", "army", "town-defeated",
                                              "town-taken", *MERC_OUTCOMES),
                        default="held")
    parser.add_argument("--stop-at-notice", action="store_true",
                        help="with town-taken: stop the server while the notice is open: it closes the box itself and saves")
    parser.add_argument("--with-scene", action="store_true", help="with town-taken: a cutaway scene comes due in the same minute")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.with_scene and args.outcome != "town-taken":
        parser.error("--with-scene goes with --outcome town-taken")
    if args.stop_at_notice and args.outcome != "town-taken":
        parser.error("--stop-at-notice goes with --outcome town-taken")
    return args


def parse_resolution(text):
    """The server's autoresolve summary line, or None."""
    match = RESOLVED.search(text)
    if not match:
        return None
    x, y, outcome, militia, lost, enemies, killed, seconds, sector_lost, mercs, mercs_killed = match.groups()
    return {"x": int(x), "y": int(y), "held": outcome == "held", "captured": outcome == "captured", "militia": int(militia),
            "militia_lost": int(lost), "enemies": int(enemies), "enemies_killed": int(killed), "battle_seconds": int(seconds),
            "sector_lost": sector_lost == "1", "mercs": int(mercs), "mercs_killed": int(mercs_killed)}


def merc_states(text):
    """The test host's last sight of each unconscious merc: {merc: (life, dead, prisoner, sector)}."""
    return {(int(m[1]), int(m[2])): (int(m[3]), m[4] == "1", m[5] == "1", (int(m[6]), int(m[7]))) for m in MERC.finditer(text)}


def check_mercs(resolution, mercs, outcome):
    """The unconscious mercs took part, and what the battle did to them stuck."""
    if resolution["mercs"] != MERC_OUTCOMES[outcome] or len(mercs) != resolution["mercs"]:
        raise SmokeFailure(f"the battle had {resolution['mercs']} of the {len(mercs)} unconscious merc(s)")
    dead = sum(life == 0 and gone for life, gone, _, _ in mercs.values())
    taken = sum(life > 0 and prisoner for life, _, prisoner, _ in mercs.values())
    if dead != resolution["mercs_killed"] or taken != (len(mercs) - dead if outcome == "mercs-captured" else 0) or (
            outcome in KILLED_OUTCOMES and dead != len(mercs)):
        raise SmokeFailure(f"the mercs of {outcome} ended as {mercs}, not as {resolution} says")


def control_changes(text):
    """The test host's observations of the attacked sector: (enemy-held, box)."""
    return [(match.group(1) == "1", match.group(2) == "1") for match in CONTROL.finditer(text)]


def expected_notice(resolution, important=False):
    """The battle notice both clients must show for this resolution. Only a
    lost town, mine or SAM site raises the stock "enemy has taken" box that
    the notice absorbs."""
    return {"outcome": MILITIA_HELD if resolution["held"] else MERCS_CAPTURED if resolution.get("captured") else
            MERCS_KILLED if resolution.get("mercs") else MILITIA_DEFEATED, "x": resolution["x"], "y": resolution["y"],
            "z": 0, "sector_control_lost": important and resolution["sector_lost"],
            "militia_lost": min(resolution["militia_lost"], 255),
            "enemies_killed": min(resolution["enemies_killed"], 255)}


def skip_scene_if_shown(probes, guard, timeout, evidence):
    """The militia battle can be the campaign's first battle against the army
    (the seeded starter victory sets no facts): stock then starts the queen's
    first-battle Meanwhile scene, which holds the clock. Skip it as a player
    would. Returns True when a scene was skipped."""
    deadline = time.monotonic() + timeout
    views = paired_query(probes, "MEANWHILE_UI", "meanwhile_ui", deadline, guard)
    if not any(validate_scene(view) for view in views):
        return False
    if any(view["scene"] not in (0, 1) for view in views):  # another scene than the first battle's
        return skip_scene(probes, guard, timeout, evidence)
    skip_first_battle(probes, guard, deadline, evidence)
    return True


def check_resolution(resolution, outcome):
    """The server's autoresolve summary must match the seeded battle."""
    target = (10, 1) if outcome == "town-defeated" else (9, 2)
    if (outcome == "mercs-captured") != resolution["captured"]:
        raise SmokeFailure(f"unexpected autoresolve result: {resolution}")
    if (resolution["x"], resolution["y"]) != target or resolution["held"] != (outcome in HELD_OUTCOMES):
        raise SmokeFailure(f"unexpected autoresolve result: {resolution}")
    if outcome == "army" and resolution["enemies"] < ARMY:
        raise SmokeFailure(f"not the whole army came: {resolution}")
    if outcome in HELD_OUTCOMES and resolution["enemies_killed"] != resolution["enemies"]:
        raise SmokeFailure(f"the militia held without killing every attacker: {resolution}")
    if outcome not in HELD_OUTCOMES and resolution["militia_lost"] != resolution["militia"]:
        raise SmokeFailure(f"the militia lost without losing every defender: {resolution}")
    if resolution["sector_lost"] == resolution["held"]:
        raise SmokeFailure(f"the militia must keep a sector they held and lose one they did not: {resolution}")


def leader_index(campaigns):
    leaders = [index for index, value in enumerate(campaigns) if value["local_leader"]]
    if len(leaders) != 1:
        raise SmokeFailure("exactly one client must hold the time controls")
    return leaders[0]


def run_until_notice(probes, guard, server, timeout, evidence):
    """The leader runs the clock until both clients show the same militia notice."""
    deadline = time.monotonic() + timeout
    leader = leader_index(ready_campaigns(probes, guard, deadline))
    last_time = 0
    while time.monotonic() < deadline:
        views = paired_query(probes, "BATTLE_NOTICE_UI", "battle_notice_ui", deadline, guard)
        if all(validate_notice(view) for view in views) and scope(views[0]) == scope(views[1]):
            evidence["notice_views"] = deepcopy(views)
            return leader, views
        if skip_scene_if_shown(probes, guard, timeout, evidence):
            continue
        campaigns = ready_campaigns(probes, guard, deadline)
        if not campaigns[0]["compression_active"] and not any(validate_notice(view) for view in views):
            last_time = press_run(probes[leader], guard, last_time, evidence)
        time.sleep(1.0)
    raise SmokeFailure(f"no militia battle notice reached both clients: {log_text(server)[-400:]}")


def run_until_window(probes, guard, server, timeout, evidence):
    """The leader runs the clock until both clients show stock's autoresolve window."""
    deadline = time.monotonic() + timeout
    leader = leader_index(ready_campaigns(probes, guard, deadline))
    last_time = 0
    while time.monotonic() < deadline:
        seen = [window(probe, "autoresolve", guard, deadline) for probe in probes]
        if all(seen):
            if seen[0]["fight"] != seen[1]["fight"]:
                raise SmokeFailure(f"the players see different battles: {seen}")
            evidence["windows"] = seen
            return leader
        if any(seen) or skip_scene_if_shown(probes, guard, timeout, evidence):
            continue
        if not ready_campaigns(probes, guard, deadline)[0]["compression_active"]:
            last_time = press_run(probes[leader], guard, last_time, evidence)
        time.sleep(1.0)
    raise SmokeFailure(f"no autoresolve window reached both clients: {log_text(server)[-400:]}")


def watch_battle(probes, guard, server, timeout, evidence, outcome):
    """The battle in the window, up to its Done, which the non-leader presses. Time stands still until then. Returns the
    leader and the server's summary."""
    leader = run_until_window(probes, guard, server, timeout, evidence)
    before = ready_campaigns(probes, guard, time.monotonic() + timeout)[0]
    if before["compression_active"]:
        raise SmokeFailure(f"the clock runs behind the autoresolve window: {before}")
    if not finish_autoresolve([probes[1 - leader]], guard, timeout):
        raise SmokeFailure("the autoresolve window closed by itself")
    deadline = time.monotonic() + timeout
    while not (resolution := parse_resolution(log_text(server))):
        if time.monotonic() > deadline:
            raise SmokeFailure("the battle closed without an autoresolve summary")
        time.sleep(0.1)
    check_resolution(resolution, outcome)
    # Stock charges the battle's own length when the window goes, and nothing else.
    due = before["world_seconds"] + resolution["battle_seconds"]
    after = None
    while time.monotonic() < deadline:
        after = ready_campaigns(probes, guard, deadline)[0]
        if after["world_seconds"] >= due:
            break
        time.sleep(0.1)
    if after is None or after["world_seconds"] != due:
        raise SmokeFailure(f"the clock did not move by the battle's {resolution['battle_seconds']} seconds: "
                           f"{before['world_seconds']} -> {after and after['world_seconds']}")
    if any(window(probe, "autoresolve", guard, deadline) for probe in probes):
        raise SmokeFailure("a player still sees the autoresolve window after Done")
    return leader, resolution


# Stock's sentences about a sector the army took (the town, any sector, the SAM site, the
# mine) and about one it has reached.
LOSS_WORDS = ("Enemy forces have just taken over ", "The enemy has taken over sector ", "The SAM site in ", "The mine in ")
INVASION_WORDS = ("Enemy forces have just invaded ", "Enemy forces have just been spotted in ")


def notice_text(view):
    """How stock's OK box begins: a battle the militia fought, or a sector the army took while nobody was there."""
    if view["outcome"] == SECTOR_LOST:
        return LOSS_WORDS
    if view["outcome"] in (MERCS_KILLED, MERCS_CAPTURED):
        sector = f"{chr(ord('A') + view['y'] - 1)}{view['x']}"
        return f"Enemies attack your mercs in sector {sector}" # stock adds the sector's kind ("B9: Forest")
    return INVASION_WORDS


def notice_fate(view):
    """The sentence that tells how it ended for the militia, or for unconscious mercs."""
    if view["outcome"] == SECTOR_LOST:
        return ""
    if view["outcome"] in (MERCS_KILLED, MERCS_CAPTURED):
        return ("None of your mercs are able to fight! "
                f"{'They were killed.' if view['outcome'] == MERCS_KILLED else 'They were captured.'}")
    held = "held" if view["outcome"] == MILITIA_HELD else "were defeated"
    return f"The militia {held}: {view['militia_lost']} militia lost, {view['enemies_killed']} enemies killed."


def told_in_full(view, text):
    """Whether the box tells how it ended, and last that the sector is lost when it is."""
    fate = notice_fate(view)
    if not fate:
        return True
    _, found, after = text.partition(fate)
    return bool(found) and (after.startswith(tuple(f" {words}" for words in LOSS_WORDS)) if view["sector_control_lost"]
                            else not after)


def acknowledge(probes, guard, views, sender, timeout, evidence):
    deadline = time.monotonic() + timeout
    before = query(probes[sender], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
    validate_ui(before)
    previous = before["action_result"]["request_id"] if before["action_result"] else 0
    record = {"sender": sender, "views": deepcopy(views), "inputs": []}
    evidence["acknowledgement"] = record
    # Stock's OK box (11.25) tells the outcome; Enter answers it.
    view = views[sender]
    text = notice_text(view)
    shown = wait_campaign_box(lambda: query(probes[sender], "BATTLE_NOTICE_UI", "battle_notice_ui", deadline, guard),
                              "battle_notice_ui", validate_notice, scope, scope(view), deadline, text, (OK_LABEL,))
    record["box"] = deepcopy(shown["box"])
    if not told_in_full(view, shown["box"]["text"]):
        raise SmokeFailure(f"the box does not tell how it ended: {shown['box']['text']}")
    send_key(probes[sender], view, KEY_ENTER, deadline, guard, record)
    while time.monotonic() < deadline:
        ui = query(probes[sender], "CAMPAIGN_UI", "campaign_ui", deadline, guard)
        validate_ui(ui)
        result = ui["action_result"]
        if result and result["request_id"] > previous:
            validate_action_result(result)
            record["receipt"] = deepcopy(result)
            if result["action"] != ACKNOWLEDGE_BATTLE_NOTICE or result["decision"] != views[sender]["notice"] or result["outcome"] != 1:
                raise SmokeFailure(f"the militia notice acknowledgement was not applied: {result}")
            break
        time.sleep(0.05)
    else:
        raise SmokeFailure("no receipt for the militia notice acknowledgement")
    while time.monotonic() < deadline:
        views = paired_query(probes, "BATTLE_NOTICE_UI", "battle_notice_ui", deadline, guard)
        if not any(validate_notice(view) for view in views):
            return
        time.sleep(0.1)
    raise SmokeFailure("the militia notice stayed visible after its acknowledgement")


def run_until_seeded(probes, guard, server, timeout, evidence):
    """The leader runs the clock until the test host seeds the attack (stock takes prisoners from day 4 on)."""
    deadline = time.monotonic() + timeout
    leader = leader_index(ready_campaigns(probes, guard, deadline))
    last_time = 0
    while SEEDED_MARKER not in log_text(server):
        if time.monotonic() > deadline:
            raise SmokeFailure("the attack was never seeded")
        skip_scene_if_shown(probes, guard, timeout, evidence)
        if not ready_campaigns(probes, guard, deadline)[0]["compression_active"]:
            last_time = press_run(probes[leader], guard, last_time, evidence)
        time.sleep(1.0)


def stop_and_resume(supervisor, server, fixture, run, environment, timeout):
    """The server saves the campaign after the battle and takes it up again."""
    before = checkpoint_record(run / "server-state")
    supervisor.stop(server, expected_exit=0, timeout_seconds=120)
    after = checkpoint_record(run / "server-state")
    if after["generation"] <= before["generation"] or after["save_header"]["world_loaded"]:
        raise SmokeFailure(f"no newer map save: {before['generation']} -> {after['generation']}")
    port = free_loopback_port()
    again = supervisor.start("server-resumed", server_command(fixture, run / "server-state", port, "resume"), run / "server",
                             dict(environment, JA2_COOP_ENTRY_TEST_MODE="plain-resume"))
    wait_for_marker(again, f"{RESUMED}{port}", timeout)
    supervisor.stop(again, expected_exit=0, timeout_seconds=120)
    return {"before": before["generation"], "after": after["generation"]}


def stop_sequence_ok(text):
    """The stop closed the open box, waited for it, and nothing failed."""
    position = 0
    for marker in STOP_MARKERS:
        position = text.find(marker, position)
        if position < 0:
            return False
    return STOP_FAILED not in text


def stop_at_notice(supervisor, server, clients, run):
    """SIGTERM while both players still see the box: the server closes it and saves the campaign on the map."""
    before = checkpoint_record(run / "server-state")
    supervisor.stop(server, expected_exit=0, timeout_seconds=120)
    if not stop_sequence_ok(log_text(server)):
        raise SmokeFailure("the stop did not close the open notice and save")
    for client in clients:
        halt(client)
    final = checkpoint_record(run / "server-state")
    if final["generation"] <= before["generation"] or final["save_header"]["world_loaded"]:
        raise SmokeFailure(f"no newer map save: {before['generation']} -> {final['generation']}")
    return {"before": before["generation"], "after": final["generation"]}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("militia battle probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-militia-battle-"))
    print(f"Installed militia battle logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_militia_attack_headless_autoresolve", "requested_outcome": args.outcome,
                "seeded_native_fixture": True, "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_MILITIA_ATTACK=args.outcome,
                                       **({"JA2_COOP_ENTRY_SCENE": "1"} if args.with_scene else {})))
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
        if args.outcome == "held-loaded":
            # The players stay in the won A9 (world loaded, clock running); the
            # attackers reach B9 elsewhere and the server brings both players
            # back to the map for it, instead of a stock box nobody answers.
            wait_for_marker(server, SEEDED_MARKER, timeout)
            wait_for_marker(server, MAP_RETURN_MARKER, timeout)
            wait_count(server, CHECKPOINT_MARKER, 1, timeout)
            evidence["returned_for_the_decision"] = True
        else:
            evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)
            wait_count(server, CHECKPOINT_MARKER, 1, timeout)
            if args.outcome != "mercs-captured":
                wait_for_marker(server, SEEDED_MARKER, timeout)
        guard = qualification_guard(server, clients, planned_reconnects=1)
        probes = [_Probe(client) for client in clients]
        if args.outcome == "mercs-captured":
            run_until_seeded(probes, guard, server, args.timeout_seconds, evidence)

        resolution = {"held": False, "militia": 0, "militia_lost": 0, "enemies": 0, "enemies_killed": 0, "sector_lost": True}
        if args.outcome != "town-taken":
            leader, resolution = watch_battle(probes, guard, server, timeout, evidence, args.outcome)
        evidence["resolution"] = resolution
        views = []
        if args.outcome.startswith("town"):
            # A lost town: the stock sector-lost box became a SectorLost notice.
            leader, views = run_until_notice(probes, guard, server, timeout, evidence)
            wanted = {"outcome": SECTOR_LOST, "x": 10, "y": 1, "z": 0, "sector_control_lost": True,
                      "militia_lost": 0, "enemies_killed": 0}
        for view in views:
            if any(view[key] != value for key, value in wanted.items()) or not view["enabled"] or view["pending"]:
                raise SmokeFailure(f"a client shows a different militia notice: {view} != {wanted}")

        # The notice, if there is one, holds the clock: world time stands still and running is refused.
        held = ready_campaigns(probes, guard, time.monotonic() + timeout)
        if args.with_scene and str(held[0]["world_seconds"]) not in (times := FLOWERS_PENDING.findall(log_text(server))):
            raise SmokeFailure(f"no scene came due in the minute of the notice ({held[0]['world_seconds']}): {times}")
        if held[0]["compression_active"] or held[0]["world_seconds"] != held[1]["world_seconds"] or held[0]["phase"] != 2:
            raise SmokeFailure(f"the clock is not held on the map: {held[0]}")
        if views:
            outcomes = evidence.setdefault("run_outcomes", [])
            seen = len(outcomes)
            press_run(probes[leader], guard, 0, evidence)
            if len(outcomes) > seen and outcomes[-1] != TIME_NATIVE_BLOCKED:
                raise SmokeFailure(f"running time past an unacknowledged militia notice must be refused: {outcomes[-1]}")
        still = ready_campaigns(probes, guard, time.monotonic() + timeout)
        if still[0]["world_seconds"] != held[0]["world_seconds"]:
            raise SmokeFailure("the clock moved while the militia notice awaited acknowledgement")
        evidence["held_world_seconds"] = held[0]["world_seconds"]

        if args.stop_at_notice:
            evidence["stop"] = stop_at_notice(supervisor, server, clients, run)
            evidence["passed"] = True
            print(f"PASS: stopped with the notice of {args.outcome} open, the server closed the box itself and saved "
                  f"checkpoint {evidence['stop']['after']}.", flush=True)
            return 0
        if views:
            acknowledge(probes, guard, views, 1 - leader, timeout, evidence)
            wait_for_marker(server, ACKNOWLEDGED_MARKER, timeout)
        start = still[0]["world_seconds"]
        deadline = time.monotonic() + timeout
        last_time = 0
        while time.monotonic() < deadline:
            skip_scene_if_shown(probes, guard, timeout, evidence)
            last_time = press_run(probes[leader], guard, last_time, evidence)
            moving = ready_campaigns(probes, guard, deadline)
            if moving[0]["world_seconds"] > start:
                break
            time.sleep(1.0)
        else:
            raise SmokeFailure("the clock did not run again after the acknowledgement")
        # Keep the campaign running for a while: the attackers now take the
        # sector, and the clock must keep moving through that native change.
        settle = time.monotonic() + 20
        while time.monotonic() < settle:
            skip_scene_if_shown(probes, guard, timeout, evidence)
            last_time = press_run(probes[leader], guard, last_time, evidence)
            time.sleep(2.0)
        skip_scene_if_shown(probes, guard, timeout, evidence)
        last_time = press_run(probes[leader], guard, last_time, evidence)
        later = ready_campaigns(probes, guard, time.monotonic() + timeout)
        evidence["after_settle"] = later[0]
        if later[0]["world_seconds"] <= moving[0]["world_seconds"]:
            raise SmokeFailure(f"the clock stopped after the militia battle: {later[0]}")
        changes = control_changes(log_text(server))
        evidence["control_changes"] = changes
        if args.outcome == "promoted":
            # The stock promotions box opens on the server's map and the co-op
            # policy answers it (its callback only redraws): it must have opened,
            # been answered, and be closed again.
            answered = PROMOTION_ANSWERED.findall(log_text(server))
            evidence["promotion_box"] = answered
            if not answered or not any(box for _, box in changes):
                raise SmokeFailure(f"no militia promotion box was opened and answered on the server: {changes}")
            if changes[-1][1]:
                raise SmokeFailure("a native message box is still open on the server")
            # Nobody sees that box: each player reads its words, once, in the messages.
            for probe in probes:
                read = [text for _, text, _ in lines(message_log(probe, guard, time.monotonic() + 60))]
                if any(read.count(text) != answered.count(text) for text in answered):
                    raise SmokeFailure(f"a player did not read {answered} once: {read}")
        elif any(box for _, box in changes):
            raise SmokeFailure("a native message box opened on the server")
        if not changes or changes[-1][0] != (not resolution["held"]):
            raise SmokeFailure(f"the attacked sector did not end with the right owner: {changes}")
        if args.outcome in MERC_OUTCOMES:
            evidence["mercs"] = {str(merc): state for merc, state in merc_states(log_text(server)).items()}
            check_mercs(resolution, merc_states(log_text(server)), args.outcome)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        if args.outcome in MERC_OUTCOMES:
            evidence["resume"] = stop_and_resume(supervisor, server, fixture, run, environment, timeout)
        evidence["passed"] = True
        if args.outcome in MERC_OUTCOMES:
            print(f"PASS: {resolution['mercs']} unconscious merc(s) in B9, {args.outcome}: both clients showed the autoresolve "
                  f"({resolution['mercs_killed']} killed), the clock ran again after the non-leader's Done, and the campaign "
                  f"saved and resumed.", flush=True)
            return 0
        where = "A10 (Omerta)" if args.outcome.startswith("town") else "B9"
        print(f"PASS: militia-held {where}, {args.outcome}: "
              f"{resolution['militia_lost']}/{resolution['militia']} militia lost, "
              f"{resolution['enemies_killed']}/{resolution['enemies']} attackers killed; both clients showed it, "
              f"the clock was held until the non-leader closed it and then ran again.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed militia battle failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "militia-battle-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
