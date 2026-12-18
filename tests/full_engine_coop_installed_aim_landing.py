#!/usr/bin/env python3
"""Installed wall 4: a hired AIM merc's landing comes due while players are in a sector.

Two clients win the starter battle (seeded). The test host hires an AIM merc
(seeded: the hiring probe proves the players' own hire through the laptop)
and has the landing come due while the players are in a sector:

  --path map     the reproduced wall. Back on the map, the merc is hired to land
                 in A9; a follower takes everyone back into the peaceful A9
                 (stock's Tactical button) and the host moves the landing to
                 the next game minute. The landing waits for the map: the server
                 holds the clock and takes both players back to the map, and the
                 merc lands there once the time leader runs the clock.
  --path beside  the same, with the landing zone in a quiet sector next to A9:
                 the merc lands there on the strategic map while A9 stays loaded.
  --path battle  the merc is hired during the starter battle to land in A9, due
                 at the next clock second (the battle runs the campaign clock
                 only in real time, until a sighting turns it turn-based). The
                 landing waits for the battle; after the seeded victory (A9
                 still loaded) it waits for the map as above.

Required on every path: the server survives (no checked-arrival failure; exit 0
at the stop); the merc is hired, lands exactly once and is placed (both
clients' rosters show them out of transit, in a squad and group at the landing
sector, with stock's contract for the actual landing minute); no wait and not
the landing change money or a finance or history line; the stop's checkpoint
is clean and holds the landed merc. After a landing that waited for the map,
a follower takes everyone back into A9: the players stay there with its clock
running (the map wait was settled on the map, not left to send them back).

--resume-before-landing (map path only): once the landing waits on the map,
both clients and the server stop; a plain resume of that checkpoint must take
the waiting landing (the resume's pending-hire rule), and the merc lands once
the time leader runs the clock, as without the stop. With --overdue the test host
first moves the clock past the waiting landing without running events, as stock's
auto-bandage does at its end, so the stop saves the landing overdue: the resume
must take it, and the merc lands once, at the next minute after the time leader
runs the clock (the server books an overdue landing again).

Seeded hire and landing time; controller input, not physical OS input or
painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import apply_time, checkpoint_record, paired_query, qualification_guard, wait_ui
from full_engine_coop_installed_contracts import ready_campaigns
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_hiring import validate_economy
from full_engine_coop_installed_map_time import press_exit
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
PATHS = ("map", "beside", "battle")
CONTRACT_DAYS = 7
TIME_FIVE_MINUTES = 2
# Map returns each path takes; every one reconnects both clients. The map and
# battle paths re-enter A9 after the landing and leave it again.
PLANNED_RECONNECTS = {"map": 3, "beside": 2, "battle": 2}
# The re-entered A9's clock must run at least this many game seconds while it
# is watched (the won sector runs the tactical rate, about one per second).
REENTRY_WATCH_SECONDS = 10
REENTRY_MIN_ADVANCE = 4
MAP_RETURN_MARKER = "[dedicated] a campaign decision needs the map; returning to the strategic map"
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
ENTERED_MARKER = "[dedicated] peaceful sector entered (9,1,0)"
FAILURE_MARKERS = ("[dedicated] checked AIM arrival failed", "[dedicated] AIM landing could not wait",
                   "[dedicated] final co-op checkpoint failed", "[dedicated] fatal game-loop exception",
                   "co-op runtime failed")
HIRED = re.compile(
    r"\[co-op entry test\] aim landing hired: path=(?P<path>\w+); actor=(?P<slot>\d+):(?P<incarnation>\d+); "
    r"profile=(?P<profile>\d+); arrival=(?P<arrival>\d+); landing=(?P<x>\d+),(?P<y>\d+); "
    r"contract-end=(?P<end>-?\d+); minute=(?P<minute>\d+); world=(?P<wx>-?\d+),(?P<wy>-?\d+),(?P<wz>-?\d+); "
    r"enemies=(?P<enemies>\d); balance=(?P<balance>-?\d+); finance=(?P<finance>\d+); history=(?P<history>\d+); "
    r"ledgers=(?P<ledgers>\d)")
MOVED = re.compile(
    r"\[co-op entry test\] aim landing moved: path=(?P<path>\w+); actor=(?P<slot>\d+):(?P<incarnation>\d+); "
    r"arrival=(?P<before>\d+)->(?P<arrival>\d+); contract-end=(?P<end>-?\d+); added=(?P<added>\d); "
    r"events=(?P<events>\d+); world=(?P<wx>-?\d+),(?P<wy>-?\d+),(?P<wz>-?\d+)")
REBOOKED = re.compile(
    r"\[co-op entry test\] aim landing rebooked: path=(?P<path>\w+); actor=(?P<slot>\d+):(?P<incarnation>\d+); "
    r"arrival=(?P<arrival>\d+); minute=(?P<minute>\d+); balance=(?P<balance>-?\d+); finance=(?P<finance>\d+); "
    r"history=(?P<history>\d+); ledgers=(?P<ledgers>\d); world=(?P<wx>-?\d+),(?P<wy>-?\d+),(?P<wz>-?\d+); "
    r"battle=(?P<battle>\d)")
SETTLED = re.compile(
    r"\[co-op entry test\] aim landing settled: path=(?P<path>\w+); actor=(?P<slot>\d+):(?P<incarnation>\d+); "
    r"squad=(?P<squad>-?\d+); group=(?P<group>\d+); sector=(?P<x>\d+),(?P<y>\d+),(?P<z>\d+); in-sector=(?P<in_sector>\d); "
    r"contract-end=(?P<end>-?\d+); arrived-minute=(?P<arrived>\d+); minute=(?P<minute>\d+); balance=(?P<balance>-?\d+); "
    r"finance=(?P<finance>\d+); history=(?P<history>\d+); ledgers=(?P<ledgers>\d); "
    r"delayed-hire-events=(?P<events>\d+); world=(?P<wx>-?\d+),(?P<wy>-?\d+),(?P<wz>-?\d+); "
    r"before=(?P<balance_before>-?\d+),(?P<finance_before>\d+),(?P<history_before>\d+),(?P<before_read>\d)")
WAITS = re.compile(
    r"\[dedicated\] AIM landing waits for the (?P<reason>map|battle|next minute): actor=(?P<slot>\d+):(?P<incarnation>\d+); "
    r"landing=(?P<x>\d+),(?P<y>\d+); world=(?P<wx>-?\d+),(?P<wy>-?\d+),(?P<wz>-?\d+); "
    r"minute=(?P<before>\d+)->(?P<after>\d+); contract-end=(?P<end>-?\d+)")
LANDED = re.compile(
    r"\[dedicated\] AIM merc landed: path=(?P<path>[\w-]+); actor=(?P<slot>\d+):(?P<incarnation>\d+); "
    r"landing=(?P<x>\d+),(?P<y>\d+); group=(?P<group>\d+):(?P<group_incarnation>\d+); minute=(?P<minute>\d+); "
    r"contract-end=(?P<end>\d+); world=(?P<wx>-?\d+),(?P<wy>-?\d+),(?P<wz>-?\d+)")
OVERDUE = re.compile(
    r"\[co-op entry test\] aim landing overdue: actor=(?P<slot>\d+):(?P<incarnation>\d+); arrival=(?P<arrival>\d+); "
    r"minute=(?P<before>\d+)->(?P<after>\d+); events=(?P<events>\d+)")
INTEGER_FIELDS = re.compile(r"-?\d+")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--path", choices=PATHS, default="map")
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=420)
    parser.add_argument("--resume-before-landing", action="store_true",
                        help="map path only: stop while the landing waits on the map, resume, then land")
    parser.add_argument("--overdue", action="store_true",
                        help="with --resume-before-landing: the clock jumps past the landing before the stop")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.resume_before_landing and args.path != "map":
        parser.error("--resume-before-landing applies to the map path only")
    if args.overdue and not args.resume_before_landing:
        parser.error("--overdue needs --resume-before-landing")
    return args


def records(pattern, text):
    """Every match of `pattern` in `text`, its integer fields as ints."""
    rows = []
    for match in pattern.finditer(text):
        row = match.groupdict()
        rows.append({key: int(value) if INTEGER_FIELDS.fullmatch(value) else value for key, value in row.items()})
    return rows


def stock_contract_end(minute, days):
    """Stock's contract end for a merc landing at `minute` (MercArrivesCallback): midnight of the landing
    day plus the days, at the landing's hour."""
    return (minute // 1440 + days) * 1440 + ((minute % 1440) // 60) * 60


def expected_landed_path(path):
    """The server's landed line: beside lands while A9 stays loaded; the others land on the worldless map."""
    return "beside-loaded-world" if path == "beside" else "map"


def landing_problems(path, text):
    """What the server log says is wrong with one path's landing (empty when it holds)."""
    problems = [f"server log has {marker!r}" for marker in FAILURE_MARKERS if marker in text]
    hired, landed, settled = records(HIRED, text), records(LANDED, text), records(SETTLED, text)
    waits = records(WAITS, text)
    if len(hired) != 1:
        return problems + [f"expected one seeded hire, found {len(hired)}"]
    hire = hired[0]
    actor = (hire["slot"], hire["incarnation"])
    if hire["path"] != path or not hire["ledgers"]:
        problems.append(f"seeded hire is not this path's or its ledgers were unreadable: {hire}")
    if len(landed) != 1:
        problems.append(f"expected exactly one landing, found {len(landed)}")
    if len(settled) != 1:
        problems.append(f"expected one settled report, found {len(settled)}")
    if problems:
        return problems
    land, settle = landed[0], settled[0]
    if (land["slot"], land["incarnation"]) != actor or (settle["slot"], settle["incarnation"]) != actor:
        problems.append("the landed merc is not the hired one")
    if land["path"] != expected_landed_path(path):
        problems.append(f"landed by {land['path']!r}, expected {expected_landed_path(path)!r}")
    if (land["x"], land["y"]) != (hire["x"], hire["y"]) or (settle["x"], settle["y"], settle["z"]) != (hire["x"], hire["y"], 0):
        problems.append("the merc did not land at the hire's landing zone")
    if land["end"] != stock_contract_end(land["minute"], CONTRACT_DAYS) or settle["end"] != land["end"]:
        problems.append(f"contract end {land['end']} is not stock's for minute {land['minute']}")
    if settle["arrived"] != land["minute"] or settle["in_sector"] or settle["squad"] < 0 or not settle["group"]:
        problems.append(f"the landed merc is not placed on the strategic map: {settle}")
    # The ledgers the fixture read just before the landing could come due (after
    # the battle on that path, whose own history line comes first).
    before = (settle["balance_before"], settle["finance_before"], settle["history_before"])
    after = (settle["balance"], settle["finance"], settle["history"])
    if after != before or not settle["ledgers"] or not settle["before_read"]:
        problems.append(f"the landing changed the money or a ledger: {before} -> {after}")
    if path != "battle" and before != (hire["balance"], hire["finance"], hire["history"]):
        problems.append("the money or a ledger changed between the hire and the landing: "
                        f"{(hire['balance'], hire['finance'], hire['history'])} -> {before}")
    if settle["events"]:
        problems.append(f"{settle['events']} delayed-hire events remain after the landing")
    reasons = [wait["reason"] for wait in waits]
    if any((wait["slot"], wait["incarnation"]) != actor for wait in waits):
        problems.append("a wait names another merc")
    # Each wait as the test host saw it, with the money and ledgers right after
    # it: before the victory they are the hire's, so no wait moved any of them.
    rebooks = {row["arrival"]: row for row in records(REBOOKED, text)}
    hired_ledgers = (hire["balance"], hire["finance"], hire["history"])
    for wait in waits:
        rebook = rebooks.get(wait["after"])
        if rebook is None or (rebook["slot"], rebook["incarnation"]) != actor or not rebook["ledgers"]:
            problems.append(f"the test host did not see the wait to minute {wait['after']} with readable ledgers")
        elif (path != "battle" or wait["reason"] == "battle") and \
                (rebook["balance"], rebook["finance"], rebook["history"]) != hired_ledgers:
            problems.append(f"the {wait['reason']} wait to minute {wait['after']} changed the money or a ledger: "
                            f"{hired_ledgers} -> {(rebook['balance'], rebook['finance'], rebook['history'])}")
    if any(wait["after"] <= wait["before"] for wait in waits) or \
            any(later["before"] != earlier["after"] for earlier, later in zip(waits, waits[1:])):
        problems.append("the waits did not book one landing for later minutes, one after the other")
    if path == "beside":
        if waits:
            problems.append(f"a landing beside the loaded world waited: {reasons}")
        if (land["wx"], land["wy"], land["wz"]) != (9, 1, 0) or (settle["wx"], settle["wy"], settle["wz"]) != (9, 1, 0):
            problems.append("A9 did not stay loaded while the merc landed beside it")
    else:
        if "map" not in reasons:
            problems.append("the landing never waited for the map")
        if path == "battle" and (not reasons or reasons[0] != "battle"):
            problems.append("the landing did not first wait for the battle")
        if path == "map" and "battle" in reasons:
            problems.append("a peaceful landing waited for a battle")
        if (land["wx"], land["wy"], land["wz"]) != (0, 0, -1):
            problems.append("the waited landing did not happen on the worldless map")
    return problems


def resumed_landing_problems(before_stop, resumed, days=CONTRACT_DAYS, overdue=False):
    """What is wrong with a landing that waited on the map across a stop and a resume (empty when it holds).

    `before_stop` is the first server's log, `resumed` the resumed server's. The resumed host seeds nothing,
    so its own landed line is the evidence; actor incarnations may change across the resume, slots do not."""
    problems = [f"server log has {marker!r}" for text in (before_stop, resumed) for marker in FAILURE_MARKERS
                if marker in text]
    hired, waits = records(HIRED, before_stop), records(WAITS, before_stop)
    if len(hired) != 1 or not waits or waits[-1]["reason"] != "map":
        return problems + ["the first server did not hire once and end on a wait for the map"]
    if records(LANDED, before_stop):
        problems.append("the merc landed before the stop")
    if "[dedicated] co-op campaign resumed" not in resumed:
        problems.append("the second server did not resume the campaign")
    landed = records(LANDED, resumed)
    if len(landed) != 1:
        return problems + [f"expected exactly one landing after the resume, found {len(landed)}"]
    hire, land, booked = hired[0], landed[0], waits[-1]["after"]
    if land["slot"] != hire["slot"] or (land["x"], land["y"]) != (hire["x"], hire["y"]) or land["path"] != "map":
        problems.append(f"the resumed landing is not the hired merc's, on the map, at the landing zone: {land}")
    if land["end"] != stock_contract_end(land["minute"], days):
        problems.append(f"contract end {land['end']} is not stock's for minute {land['minute']}")
    again = records(WAITS, resumed)
    if not overdue:
        if land["minute"] != booked:
            problems.append(f"the resumed merc landed at minute {land['minute']}, not the booked {booked}")
        if again:
            problems.append("the resumed landing waited again")
        return problems
    # Overdue when saved: booked once more, for the next minute, and landed then.
    shifted = records(OVERDUE, before_stop)
    if len(shifted) != 1 or shifted[0]["arrival"] != booked or shifted[0]["after"] <= booked:
        problems.append(f"the first server did not move the clock past the booked minute once: {shifted}")
    if len(again) != 1 or again[0]["reason"] != "next minute" or again[0]["before"] != booked or \
            again[0]["slot"] != hire["slot"]:
        problems.append(f"the resumed overdue landing was not booked again once for the next minute: {again}")
    elif land["minute"] != again[0]["after"] or land["minute"] <= booked:
        problems.append(f"the resumed merc landed at minute {land['minute']}, not the rebooked {again[0]['after']}")
    return problems


def check_landing(path, text, resumed_from=None, overdue=False):
    """The landing's problems: one server's log, or the stopped and the resumed server's logs."""
    return landing_problems(path, text) if resumed_from is None else \
        resumed_landing_problems(resumed_from, text, overdue=overdue)


def roster_row(economy, actor):
    rows = [row for row in economy.get("roster", []) if tuple(row["actor"]) == actor]
    return rows[0] if len(rows) == 1 else None


def pending_on(economy, actor, arrival):
    row = roster_row(economy, actor)
    return bool(row and row["pending_hire"] and row["arrival_minutes"] == arrival)


def placed_on(economy, actor, sector, contract_end):
    row = roster_row(economy, actor)
    return bool(row and not row["pending_hire"] and not row["in_sector"] and not row["between"] and
                row["assignment"] >= 0 and row["group"] != [0, 0] and row["sector"] == list(sector) and
                row["contract_end_minutes"] == contract_end)


def wait_line(server, pattern, timeout, what, guard, predicate=lambda row: True):
    """The first match of `pattern` in the server log that `predicate` takes (or a failure naming `what`)."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        guard()
        rows = [row for row in records(pattern, log_text(server)) if predicate(row)]
        if rows:
            return rows[0]
        time.sleep(0.2)
    raise SmokeFailure(f"the server never reported {what}")


def wait_economies(probes, guard, timeout, predicate, what):
    """Both clients' economy observations, once `predicate` holds for both."""
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        economies = paired_query(probes, "ECONOMY", "economy", deadline, guard)
        last = economies
        if all(validate_economy(value) and value["available"] for value in economies) and \
                all(predicate(value) for value in economies):
            return economies
        time.sleep(0.3)
    raise SmokeFailure(f"both clients did not show {what}: {json.dumps(last)[:1500]}")


def reentry_problems(returns_before, returns_after, seconds_before, seconds_after, minimum=REENTRY_MIN_ADVANCE):
    """What is wrong with the re-entered A9 after a landing that waited for the map (empty when it holds)."""
    problems = []
    if returns_after != returns_before:
        problems.append(f"the server took the players back to the map again ({returns_before} -> {returns_after} "
                        "returns): the landing's map wait was never settled")
    if seconds_before is None or seconds_after is None:
        problems.append("the clients never agreed on the re-entered sector's clock")
    elif seconds_after - seconds_before < minimum:
        problems.append(f"the re-entered sector's clock did not run: {seconds_before} -> {seconds_after}")
    return problems


def reentry_summary(evidence):
    """The PASS line's words for the re-entered A9 (empty on the beside path)."""
    reentry = evidence.get("reentry")
    if not reentry:
        return ""
    return (f"re-entered A9 stayed loaded with its clock running ({reentry['seconds_before']} -> "
            f"{reentry['seconds_after']}) and no further map return; ")


def leader_of(probes, guard, timeout):
    campaigns = ready_campaigns(probes, guard, time.monotonic() + timeout)
    leaders = [index for index, value in enumerate(campaigns) if value["local_leader"]]
    if len(leaders) != 1:
        raise SmokeFailure(f"expected exactly one time leader: {leaders}")
    return leaders[0]


def enter_a9(probes, guard, server, timeout, evidence, key="tactical_button"):
    """A follower takes everyone back into the won A9 with stock's Tactical button."""
    leader = leader_of(probes, guard, timeout)
    follower = 1 - leader
    entries = log_text(server).count(ENTERED_MARKER)
    deadline = time.monotonic() + timeout
    wait_ui(probes[follower], deadline, guard, lambda value: value["ready"] and value["enabled"] and
            value["decision"] == 0 and value["selected"] != [0, 0] and not value["action_pending"])
    evidence[key] = press_exit(probes[follower], guard, deadline, "tactical")["tactical_rect"]
    evidence["entering_client"] = follower
    wait_count(server, ENTERED_MARKER, entries + 1, timeout)


def shared_seconds(probes, guard, timeout):
    """The world seconds both clients show once they agree within two seconds."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        replies = paired_query(probes, "CAMPAIGN", "campaign", deadline, guard)
        if all(reply.get("ready") for reply in replies):
            values = [reply["world_seconds"] for reply in replies]
            if max(values) - min(values) <= 2:
                return min(values)
        time.sleep(0.3)
    return None


def stay_after_landing(probes, guard, server, timeout, evidence):
    """Back into A9 after a landing that waited for the map: nobody is sent back and the clock runs."""
    previous = max(_secured_marker_sectors(server), default=0)
    enter_a9(probes, guard, server, timeout, evidence, key="reentry_tactical_button")
    returns_before = log_text(server).count(MAP_RETURN_MARKER)
    first = shared_seconds(probes, guard, 60)
    watched_until = time.monotonic() + REENTRY_WATCH_SECONDS
    while time.monotonic() < watched_until:
        guard()
        if log_text(server).count(MAP_RETURN_MARKER) != returns_before:
            break
        time.sleep(0.2)
    second = shared_seconds(probes, guard, 60)
    returns_after = log_text(server).count(MAP_RETURN_MARKER)
    evidence["reentry"] = {"returns_before": returns_before, "returns_after": returns_after,
                           "seconds_before": first, "seconds_after": second}
    problems = reentry_problems(returns_before, returns_after, first, second)
    if problems:
        raise SmokeFailure("; ".join(problems))
    evidence["reentry_return"] = return_from_secured_sector(probes, guard, server, timeout, previous=previous)


def run_time_on_map(probes, guard, timeout, evidence):
    """The time leader runs the clock with stock's time keys; the landing stops it again."""
    leader = leader_of(probes, guard, timeout)
    presses, _ = apply_time(probes[leader], TIME_FIVE_MINUTES, time.monotonic() + timeout, guard)
    evidence["time_leader"] = leader
    evidence["time_presses"] = presses


def main(argv=None):
    args = parse_arguments(argv)
    path = args.path
    fixture, client_exe = (value.resolve(strict=True) for value in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the AIM landing probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    variant = (f"{path}-overdue" if args.overdue else f"{path}-resume") if args.resume_before_landing else path
    run = Path(tempfile.mkdtemp(prefix=f"ja2-coop-aim-landing-{variant}-"))
    print(f"Installed AIM landing ({path}) logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": f"aim_landing_while_players_in_a_sector_{variant}", "path": path,
                "resume_before_landing": args.resume_before_landing, "overdue": args.overdue,
                "seeded_native_fixture": True, "physical_input_verified": False, "paint_verified": False,
                "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    server = None
    resumed_from = None  # the first server's log, once the resume variant has stopped it
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       JA2_COOP_ENTRY_AIM_LANDING=path,
                                       **({"JA2_COOP_ENTRY_AIM_LANDING_OVERDUE": "1"} if args.overdue else {})))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        guard = qualification_guard(server, clients, planned_reconnects=PLANNED_RECONNECTS[path])
        probes = [_Probe(client) for client in clients]

        def win():
            seed_victory(run / "server", _states(probes, time.monotonic() + timeout, guard), 1)
            deadline = time.monotonic() + timeout
            while not _secured_marker_sectors(server):
                guard()
                if time.monotonic() > deadline:
                    raise SmokeFailure("the seeded A9 victory never secured the sector")
                time.sleep(0.2)

        if path == "battle":
            hire = wait_line(server, HIRED, timeout, "the hire during the starter battle", guard)
            evidence["hire"] = hire
            actor = (hire["slot"], hire["incarnation"])
            wait_economies(probes, guard, timeout, lambda value: pending_on(value, actor, hire["arrival"]),
                           "the pending hire in the battle")
            # Due at once, while the battle still runs in real time.
            evidence["battle_wait"] = wait_line(server, WAITS, 240, "the landing waiting for the battle", guard)
            if evidence["battle_wait"]["reason"] != "battle":
                raise SmokeFailure(f"the landing did not wait for the battle: {evidence['battle_wait']}")
            if records(LANDED, log_text(server)):
                raise SmokeFailure("the merc landed during the battle")
            win()
        else:
            win()
            evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)
            wait_count(server, CHECKPOINT_MARKER, 1, timeout)
            probes = [_Probe(client) for client in clients]
            hire = wait_line(server, HIRED, 60, "the seeded hire on the map", guard)
            evidence["hire"] = hire
            actor = (hire["slot"], hire["incarnation"])
            wait_economies(probes, guard, timeout, lambda value: pending_on(value, actor, hire["arrival"]),
                           "the pending hire on the map")
            enter_a9(probes, guard, server, timeout, evidence)
            evidence["moved"] = wait_line(server, MOVED, 120, "the landing moved into the peaceful A9", guard)
        if path != "beside":
            # The landing waits for the map: the server holds the clock and takes everyone back.
            evidence["map_wait"] = wait_line(server, WAITS, 240, "the landing waiting for the map", guard,
                                             lambda row: row["reason"] == "map")
            wait_for_marker(server, MAP_RETURN_MARKER, timeout)
            returns = 2 if path == "map" else 1
            wait_count(server, CHECKPOINT_MARKER, returns, timeout)
            probes = [_Probe(client) for client in clients]
            evidence["landings_before_time"] = len(records(LANDED, log_text(server)))
            if evidence["landings_before_time"]:
                raise SmokeFailure("the merc landed before the time leader ran the clock on the map")
            if args.resume_before_landing:
                # Stop with the landing waiting on the map, then a plain resume.
                booked = evidence["map_wait"]["after"]
                wait_economies(probes, guard, timeout, lambda value: pending_on(value, actor, booked),
                               "the landing waiting on the map")
                if args.overdue:
                    evidence["overdue"] = wait_line(server, OVERDUE, timeout, "the clock past the waiting landing", guard)
                    if evidence["overdue"]["arrival"] != booked or evidence["overdue"]["events"] != 1:
                        raise SmokeFailure(f"the clock did not move past the one waiting landing: {evidence['overdue']}")
                for client in clients:
                    supervisor.stop(client, expected_exit=0, timeout_seconds=30)
                supervisor.stop(server, expected_exit=0, timeout_seconds=120)
                resumed_from = log_text(server)
                held = checkpoint_record(run / "server-state")
                evidence["checkpoint_with_waiting_landing"] = held
                if held["save_header"]["world_loaded"] or (held["world_minutes"] <= booked if args.overdue
                                                           else held["world_minutes"] >= booked):
                    raise SmokeFailure(f"the stop's checkpoint does not hold the landing "
                                       f"{'overdue' if args.overdue else 'waiting'} on the map: {held}")
                port = free_loopback_port()
                # plain-resume: the fixture seeds nothing (no AIM variable either).
                server = supervisor.start("server-resumed", server_command(fixture, run / "server-state", port, "resume"),
                                          run / "server", dict(environment, JA2_COOP_ENTRY_TEST_MODE="plain-resume"))
                wait_for_marker(server, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{port}",
                                timeout)
                clients = [supervisor.start(f"{name}-resumed", client_command(client_exe, run / f"{name}-state", port),
                                            run / name, environment, driven=True) for name in ("client-a", "client-b")]
                wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER)], timeout)
                guard = qualification_guard(server, clients, planned_reconnects=1)
                probes = [_Probe(client) for client in clients]
                pending = wait_economies(probes, guard, timeout,
                                         lambda value: any(row["actor"][0] == actor[0] and row["pending_hire"] and
                                                           row["arrival_minutes"] == booked
                                                           for row in value.get("roster", [])),
                                         "the resumed landing still waiting")
                evidence["resumed_pending"] = [roster_row(value, next(tuple(row["actor"]) for row in value["roster"]
                                                                      if row["actor"][0] == actor[0]))
                                               for value in pending]
            run_time_on_map(probes, guard, timeout, evidence)
        evidence["landed"] = wait_line(server, LANDED, 180, "the AIM merc landing", guard)
        if resumed_from is None:
            settled = wait_line(server, SETTLED, 60, "the landed merc settled", guard)
        else:
            # The resumed host seeds nothing: the hire's values stand for the
            # values before the landing, and the landed line names the merc.
            settled = {"balance_before": hire["balance"], "finance_before": hire["finance"],
                       "history_before": hire["history"]}
            actor = (evidence["landed"]["slot"], evidence["landed"]["incarnation"])
        evidence["settled"] = settled
        sector = (hire["x"], hire["y"], 0)
        economies = wait_economies(probes, guard, timeout,
                                   lambda value: placed_on(value, actor, sector, evidence["landed"]["end"]),
                                   "the landed merc placed in the roster")
        evidence["economy_after"] = [{"balance": value["balance"], "mercenary_count": value["mercenary_count"],
                                      "row": roster_row(value, actor)} for value in economies]
        if any(value["balance"] != settled["balance_before"] for value in economies):
            raise SmokeFailure(f"the clients' balance changed with the landing: {evidence['economy_after']}")
        if path == "beside":
            # Still in A9: nobody was taken back to the map. Leave it the stock way.
            if MAP_RETURN_MARKER in log_text(server):
                raise SmokeFailure("a landing beside the loaded world took the players back to the map")
            evidence["final_return"] = return_from_secured_sector(probes, guard, server, timeout,
                                                                  previous=max(_secured_marker_sectors(server)) - 1)
            wait_count(server, CHECKPOINT_MARKER, 2, timeout)
            probes = [_Probe(client) for client in clients]
        else:
            # Back into A9 once the merc has landed on the map: the map wait
            # must be over, so the players stay with its clock running.
            stay_after_landing(probes, guard, server, timeout, evidence)
            wait_count(server, CHECKPOINT_MARKER, 1 if resumed_from is not None else 3 if path == "map" else 2, timeout)
            probes = [_Probe(client) for client in clients]
        time.sleep(2)
        text = log_text(server)
        problems = check_landing(path, text, resumed_from, overdue=args.overdue)
        evidence["problems_before_stop"] = problems
        if problems:
            raise SmokeFailure("; ".join(problems))
        before_stop = checkpoint_record(run / "server-state")
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        text = log_text(server)
        problems = check_landing(path, text, resumed_from, overdue=args.overdue)
        if problems:
            raise SmokeFailure("after the stop: " + "; ".join(problems))
        final = checkpoint_record(run / "server-state")
        evidence["checkpoints"] = {"before_stop": before_stop, "final": final}
        if (final["generation"] <= before_stop["generation"] or final["world_minutes"] < evidence["landed"]["minute"] or
                final["save_header"]["world_loaded"] or
                final["save_header"]["mercenary_count"] != evidence["economy_after"][0]["mercenary_count"]):
            raise SmokeFailure(f"the stop's checkpoint does not hold the landed campaign: {final}")
        evidence["passed"] = True
        landed = evidence["landed"]
        if resumed_from is not None:
            evidence["resumed_before_landing"] = True
        print(f"PASS ({path}{', resumed before the landing' if resumed_from is not None else ''}): hired "
              f"{hire['slot']}:{hire['incarnation']} (profile {hire['profile']}) to land at "
              f"{hire['x']},{hire['y']}; waits {[wait['reason'] for wait in records(WAITS, resumed_from or text)]}; landed once by "
              f"{landed['path']} at minute {landed['minute']} with stock's contract end {landed['end']}; both clients "
              f"show the merc placed; balance {settled['balance_before']} and ledgers "
              f"{settled['finance_before']}/{settled['history_before']} unchanged by the waits and the landing; "
              f"{reentry_summary(evidence)}clean stop checkpoint (generation {final['generation']}, "
              f"minute {final['world_minutes']}).",
              flush=True)
        return 0
    except Exception as error:
        exit_code = server.process.poll() if server is not None else None
        evidence["failure"] = str(error)
        evidence["server_exit"] = exit_code
        if server is not None:
            evidence["server_failure_lines"] = [line for line in log_text(server).splitlines()
                                                if any(marker in line for marker in FAILURE_MARKERS)][-8:]
        detail = f" (server exited with code {exit_code})" if exit_code is not None else ""
        print(f"Installed AIM landing ({path}) failed: {error}{detail}", flush=True)
        for line in evidence.get("server_failure_lines", []):
            print(f"  server: {line}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "aim-landing-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")
        print(f"evidence: {run / 'aim-landing-evidence.json'}", flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
