#!/usr/bin/env python3
"""Installed NPC conversation: talk to Fatima in Omerta A9 through Screen input.

Two clients win the starter battle (seeded) and stay in the secured A9 sector.
Client A walks its selected merc next to Fatima (profile 101); with the mouse on
her the cursor is stock's talk cursor, and a click talks to her. The
authority opens the single native talk panel; both clients must receive the
same replicated conversation and draw stock's talk panel, and only client A
may answer: its click on Friendly must advance Fatima's native line on both
replicas before its click on Done closes the panel on both. Seeded victory
only; queued Screen input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import (
    apply_time, group_with_id, order_travel, paired_query, qualification_guard, wait_shared, wait_ui,
)
from full_engine_coop_installed_assign_menu import TRAIN_MILITIA, order_by_menu
from full_engine_coop_installed_assignments import shared_balance
from full_engine_coop_installed_exit_grid import (
    click_exit, exit_grids, open_exit_menu, seed_victory, tactical_counts, travel_and_enter_a10, wait_count,
    wait_tactical,
)
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_camera import press
from full_engine_coop_installed_cursor import TALK, click, cursor_of, mouse_at
from full_engine_coop_installed_hover import actor_screen, centre
from full_engine_coop_installed_peaceful_sector import (
    _input, _secured_marker_sectors, _ui, press_exit_button, return_from_secured_sector,
)
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
FATIMA = 101
LETTER = 227
TALK_RADIUS = 4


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


def pyth_spaces(a, b, columns):
    """The stock PythSpacesAway: integer root of the squared tile distance."""
    dy, dx = a // columns - b // columns, a % columns - b % columns
    return int((dx * dx + dy * dy) ** 0.5)


def talk_tiles(state, merc, npc):
    """Free same-level tiles within the talk radius of `npc`, nearest to `merc` first."""
    columns, rows = state["columns"], state["rows"]
    occupied = {actor["grid"] for actor in state["actors"] if actor["level"] == npc["level"] and actor["life"] > 0}
    row, column = divmod(npc["grid"], columns)
    tiles = []
    for dr in range(-2, 3):
        for dc in range(-2, 3):
            r, c = row + dr, column + dc
            grid = r * columns + c
            if (dr or dc) and 0 <= r < rows and 0 <= c < columns and grid not in occupied and \
                    pyth_spaces(grid, npc["grid"], columns) < TALK_RADIUS:
                tiles.append(grid)
    # Nearest to the NPC first: K addresses the nearest visible NPC, so an
    # adjacent tile keeps a bystander from tying with the intended one.
    def squared(a, b):
        return (a // columns - b // columns) ** 2 + (a % columns - b % columns) ** 2
    return sorted(tiles, key=lambda grid: (squared(grid, npc["grid"]), squared(grid, merc["grid"]), grid))


def ring_tiles(state, merc, npc, near=5, far=7, toward=None):
    """Free same-level tiles `near`..`far` tiles (stock PythSpacesAway) from
    `npc`, nearest to the NPC first, then nearest to `toward` (default the
    merc): beyond the talk radius, so a talk click from there has the
    authority walk the merc up first (stock, 11.8)."""
    columns, rows = state["columns"], state["rows"]
    occupied = {actor["grid"] for actor in state["actors"] if actor["level"] == npc["level"] and actor["life"] > 0}
    row, column = divmod(npc["grid"], columns)
    tiles = []
    for dr in range(-far, far + 1):
        for dc in range(-far, far + 1):
            r, c = row + dr, column + dc
            grid = r * columns + c
            if 0 <= r < rows and 0 <= c < columns and grid not in occupied and \
                    near <= pyth_spaces(grid, npc["grid"], columns) <= far:
                tiles.append(grid)

    def squared(a, b):
        return (a // columns - b // columns) ** 2 + (a % columns - b % columns) ** 2
    toward = merc["grid"] if toward is None else toward
    return sorted(tiles, key=lambda grid: (pyth_spaces(grid, npc["grid"], columns), squared(grid, toward), grid))


def find_actor(state, predicate):
    matches = [actor for actor in state["actors"] if predicate(actor)]
    return matches[0] if len(matches) == 1 else None


def conversations(probes, guard, deadline):
    requests = [probe.send("CONVERSATION") for probe in probes]
    return [probe.receive(request, "conversation", deadline, guard) for probe, request in zip(probes, requests)]


def panel_seen(record):
    """The drawn panel's NPC name, big face and busy look, or None."""
    panel = record.get("panel") or {}
    return [panel.get("name"), panel.get("face"), panel.get("shaded")] if panel.get("shown") else None


def quote_text(record):
    return "".join(chr(unit) for unit in record.get("quote", []))


def wait_conversations(probes, guard, predicate, timeout, what):
    """Poll both replicas until `predicate(records)` holds on identical content."""
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        records = conversations(probes, guard, deadline)
        last = records
        same = all(r["ready"] for r in records) and len({
            (r["revision"], r["conversation"], r["npc_profile"], r["merc_profile"], tuple(r["npc"]), tuple(r["merc"]),
             r["speaking"], tuple(r["quote"])) for r in records}) == 1
        if same and predicate(records):
            return records
        time.sleep(0.1)
    raise SmokeFailure(f"replicas never agreed on {what}; last={json.dumps(last)[:600]}")


def walk_into_talk_range(probes, guard, sender, merc, npc, timeout, skip=()):
    """MOVE the merc onto a free tile within the talk radius; returns the tile."""
    state = _states(probes, time.monotonic() + timeout, guard)[sender]
    return walk_onto(probes, guard, sender, merc, [tile for tile in talk_tiles(state, merc, npc) if tile not in skip],
                     timeout, "no talk-range tile next to the NPC accepted the merc")


def walk_onto(probes, guard, sender, merc, tiles, timeout, failure="no tile accepted the merc"):
    """MOVE the merc onto the first of `tiles` (at most eight tried) that the
    authority accepts and both clients show him on; returns the tile."""
    deadline = time.monotonic() + timeout
    identity = (merc["slot"], merc["inc"])
    for target in tiles[:8]:
        request = probes[sender].send("MOVE", *identity, target)
        reply = probes[sender].receive(request, "move", deadline, guard)
        if not reply.get("submitted") or not reply.get("command"):
            continue
        attempt = min(deadline, time.monotonic() + 45)
        while time.monotonic() < attempt:
            states = _states(probes, deadline, guard)
            receipt = states[sender].get("receipt")
            if receipt and receipt["command"] == reply["command"] and receipt["status"] == 2:
                break
            actors = [find_actor(s, lambda a: (a["slot"], a["inc"]) == identity) for s in states]
            if all(a and a["grid"] == target for a in actors) and states[sender]["outstanding"] == 0:
                return target
            time.sleep(0.1)
    raise SmokeFailure(failure)


# RevisionMismatch / NotBaselineReady: explicit refusals before execution
# (the view moved on under the key). A player simply presses again.
STALE_REASONS = (5, 9)
MAXIMUM_STALE_RETRIES = 6
# Stock's "... cannot see ... to talk to them": the merc must see the person, also for the walk-up.
NO_SIGHT_TO_TALK = 29


def last_command(record):
    return (record.get("receipt") or {}).get("command", 0)


def order_sent(probe, guard, previous, within=6):
    """Whether the click made an order. As in stock a click while somebody talks can end their line, or land on the
    box with their words, and nothing else."""
    until = time.monotonic() + within
    while time.monotonic() < until:
        record = conversations([probe], guard, until + 30)[0]
        if record.get("outstanding") or last_command(record) > previous:
            return True
        time.sleep(0.1)
    return False


def command_outcome(probe, guard, previous, done, timeout, may_be_unseen=False):
    """After one submitting key: 'done' once done() holds, 'stale' when the
    authority refused the newer command before executing it, with `may_be_unseen`
    'unseen' for stock's refusal of a talk without sight; raise otherwise."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        record = conversations([probe], guard, deadline)[0]
        if done(record):
            return "done"
        receipt = record.get("receipt") or {}
        # Status 2 is a refusal before execution, 4 a native discard, 5 a cancel.
        if receipt.get("command", 0) > previous and receipt.get("status") in (2, 4, 5) and record.get("outstanding") == 0:
            if receipt.get("status") == 2 and receipt.get("reason") in STALE_REASONS:
                return "stale"
            if may_be_unseen and receipt.get("status") == 2 and receipt.get("reason") == NO_SIGHT_TO_TALK:
                return "unseen"
            raise SmokeFailure(f"the authority rejected the command: {receipt}")
        time.sleep(0.1)
    raise SmokeFailure(f"{probe.managed.name}: the command neither completed nor was refused")


def talk_click(probe, guard, npc, timeout):
    """Stock's talk cursor: with the camera on the NPC and the mouse on his
    body the cursor is the talk cursor, and a click opens the conversation."""
    deadline = time.monotonic() + timeout
    reply = probe.receive(probe.send("CENTER", npc["grid"]), ("center", "error"), deadline, guard)
    if reply.get("kind") != "center" or not reply.get("centred"):
        raise SmokeFailure(f"the camera could not be put on the NPC: {reply}")
    until = min(deadline, time.monotonic() + 20)
    seen = None
    while time.monotonic() < until:
        drawn = actor_screen(probe, guard, deadline, (npc["slot"], npc["inc"]))
        if drawn:
            point = centre(drawn["box"])
            mouse_at(probe, guard, deadline, *point)
            time.sleep(0.2)
            seen = cursor_of(probe, guard, deadline)
            if seen == TALK:
                click(probe, guard, deadline, *point, "LEFT")
                return point
        time.sleep(0.2)
    raise SmokeFailure(f"the mouse on NPC {npc['slot']}:{npc['inc']} never showed the talk cursor (cursor {seen})")


# Stock's talk panel rows, in order (ubTalkMenuApproachIDs): Come Again?
# (approach 5), Friendly (1), Direct (2), Threaten (3), Give (row 4) and
# Recruit (4); Done leaves (approach 0).
STOCK_WORDS = ["Come Again?", "Friendly", "Direct", "Threaten", "Give", "Recruit"]
APPROACH_ROWS = {5: 0, 1: 1, 2: 2, 3: 3, 4: 5}


def panel_control(panel, approach):
    """The row (or Done, for 0) a player clicks on stock's panel for an approach."""
    return panel["done"] if approach == 0 else panel["rows"][APPROACH_ROWS[approach]]


def panel_point(panel, approach):
    """Its centre: both corners of a stock region belong to it."""
    return centre(panel_control(panel, approach)["box"])


def shown_panel(probe, guard, conversation, approach, timeout):
    """The client's drawn panel for the open conversation once the control
    for `approach` answers (the line spoken; this player may answer)."""
    deadline = time.monotonic() + timeout
    record = {}
    while time.monotonic() < deadline:
        record = conversations([probe], guard, deadline)[0]
        if record.get("conversation") != conversation:
            return None
        panel = record.get("panel") or {}
        if panel.get("shown") and panel_control(panel, approach)["enabled"]:
            return panel
        time.sleep(0.2)
    raise SmokeFailure(f"{probe.managed.name}: the talk panel never offered approach {approach}: {record.get('panel')}")


def converse(probe, guard, conversation, approach, timeout, panel=None):
    """One click on the panel's control for the approach, as a player's."""
    deadline = time.monotonic() + timeout
    panel = panel or shown_panel(probe, guard, conversation, approach, timeout)
    if panel is None:
        return None
    point = panel_point(panel, approach)
    mouse_at(probe, guard, deadline, *point)
    click(probe, guard, deadline, *point, "LEFT")
    return point


def answer(probe, guard, conversation, approach, timeout, escape=False):
    """Answer (or leave) the open conversation on stock's panel and wait until
    the authority has applied that command; a stale refusal (the view moved
    on) is answered again. `escape` leaves with Esc instead of Done."""
    for _ in range(MAXIMUM_STALE_RETRIES):
        record = conversations([probe], guard, time.monotonic() + timeout)[0]
        if record.get("conversation") != conversation:
            return  # it closed or moved on by itself; nothing left to answer
        previous = last_command(record)
        if escape and approach == 0:
            if shown_panel(probe, guard, conversation, 0, timeout) is None:
                return
            press(probe, guard, time.monotonic() + timeout, "ESC")
        elif converse(probe, guard, conversation, approach, timeout) is None:
            return
        applied = lambda r: (r.get("receipt") or {}).get("command", 0) > previous and \
            (r.get("receipt") or {}).get("status") == 3
        if command_outcome(probe, guard, previous, applied, timeout) == "done":
            return
        time.sleep(0.5)
    raise SmokeFailure("a conversation answer stayed stale through every retry")


def fixture_npc(server, npc_profile):
    """The test host's latest authority-side record of an unseen NPC (grid, level, team, life, world)."""
    prefix = f"[co-op entry test] npc profile={npc_profile} "
    lines = [line for line in log_text(server).splitlines() if line.startswith(prefix)]
    if not lines:
        return None
    fields = dict(part.split("=", 1) for part in lines[-1][len("[co-op entry test] npc "):].split())
    return {name: int(value) for name, value in fields.items()}


def fixture_views(server, npc_profile, grid):
    """Tiles beyond the talk radius from which a merc sees this NPC on `grid`, as the test host worked them out."""
    prefix = f"[co-op entry test] npc-view profile={npc_profile} grid={grid} tiles="
    lines = [line[len(prefix):] for line in log_text(server).splitlines() if line.startswith(prefix)]
    return [int(tile) for tile in lines[-1].split(",") if tile] if lines else []


def fixture_npc_position(server, npc_profile):
    npc = fixture_npc(server, npc_profile)
    return npc and {"grid": npc["grid"], "level": npc["level"]}


def talk_from_afar(probes, guard, npc, timeout, evidence, views=()):
    """Stock's talk walk-up (11.8), by client B: client A's merc stands next
    to the NPC, so the team sees him; B's selected merc, beyond the talk
    radius (stepping out first if he stands inside it), clicks him with the
    talk cursor. Stock refuses that to a merc who does not see him: then B's
    merc goes to one of `views` first (she may stand in a hut), or else closer
    on the side A's merc sees him from, still beyond the radius. The authority walks B's merc up and the panel opens for that
    pair with B as its initiator, on both clients; B then leaves it (Esc)."""
    identity = (npc["slot"], npc["inc"])
    record = conversations(probes[1:], guard, time.monotonic() + timeout)[0]
    selected = tuple(record["selected"])
    states = _states(probes, time.monotonic() + timeout, guard)
    columns = states[1]["columns"]
    merc = find_actor(states[1], lambda a: (a["slot"], a["inc"]) == selected)
    seen = find_actor(states[1], lambda a: (a["slot"], a["inc"]) == identity)
    if not merc or not seen:
        raise SmokeFailure(f"client B does not show its merc {selected} and the NPC {identity}")
    if pyth_spaces(merc["grid"], seen["grid"], columns) <= TALK_RADIUS:
        evidence["afar_step_out"] = walk_onto(probes, guard, 1, merc, ring_tiles(states[1], merc, seen), timeout,
                                              "no tile beyond the talk radius accepted client B's merc")
        states = _states(probes, time.monotonic() + timeout, guard)
        merc = find_actor(states[1], lambda a: (a["slot"], a["inc"]) == selected)
        seen = find_actor(states[1], lambda a: (a["slot"], a["inc"]) == identity) or seen
    afar = {"merc": list(selected), "from": merc["grid"], "npc": seen["grid"],
            "distance": pyth_spaces(merc["grid"], seen["grid"], columns)}
    evidence["talk_from_afar"] = afar
    if afar["distance"] <= TALK_RADIUS:
        raise SmokeFailure(f"client B's merc is not beyond the talk radius: {afar}")
    nearer = None
    stale = 0
    while True:
        previous = last_command(conversations([probes[1]], guard, time.monotonic() + timeout)[0])
        talk_click(probes[1], guard, seen, timeout)
        if not order_sent(probes[1], guard, previous):
            stale += 1  # the click ended somebody's line
            if stale == MAXIMUM_STALE_RETRIES:
                raise SmokeFailure("client B's clicks from afar never made an order")
            continue
        outcome = command_outcome(probes[1], guard, previous, lambda r: r["conversation"] != 0, timeout,
                                  may_be_unseen=True)
        if outcome == "done":
            break
        if outcome == "stale":
            stale += 1
            if stale == MAXIMUM_STALE_RETRIES:
                raise SmokeFailure("client B's talk from afar stayed stale")
            time.sleep(0.5)
            continue
        afar.setdefault("unseen_from", []).append(afar["from"])
        states = _states(probes, time.monotonic() + timeout, guard)
        merc = find_actor(states[1], lambda a: (a["slot"], a["inc"]) == selected)
        if nearer is None:
            beside = tuple(conversations([probes[0]], guard, time.monotonic() + timeout)[0]["selected"])
            witness = find_actor(states[1], lambda a: (a["slot"], a["inc"]) == beside)
            nearer = ring_tiles(states[1], merc, seen, toward=witness and witness["grid"])
            if views:
                nearer = sorted(set(views) - {actor["grid"] for actor in states[1]["actors"]},
                                key=lambda grid: pyth_spaces(grid, merc["grid"], columns))
        if not nearer or len(afar["unseen_from"]) > 6:
            raise SmokeFailure(f"client B's merc never saw the NPC from beyond the talk radius: {afar}")
        afar["from"] = walk_onto(probes, guard, 1, merc, nearer, timeout,
                                 "no tile nearer to the NPC accepted client B's merc")
        afar["distance"] = pyth_spaces(afar["from"], seen["grid"], columns)
        nearer = nearer[nearer.index(afar["from"]) + 1:]
    opened = wait_conversations(
        probes, guard, lambda r: r[0]["conversation"] != 0 and not r[0]["speaking"], timeout, "the walked-up panel")
    if (tuple(opened[0]["merc"]), tuple(opened[0]["npc"])) != (selected, identity) or \
            not opened[1]["answerable"] or opened[0]["answerable"]:
        raise SmokeFailure(f"the walked-up panel is not B's merc with the NPC, answered by B: {opened}")
    here = _states(probes, time.monotonic() + timeout, guard)
    walked = [find_actor(s, lambda a: (a["slot"], a["inc"]) == selected) for s in here]
    npc_now = find_actor(here[1], lambda a: (a["slot"], a["inc"]) == identity) or seen
    if not all(walked) or len({a["grid"] for a in walked}) != 1 or walked[0]["grid"] == afar["from"] or \
            pyth_spaces(walked[0]["grid"], npc_now["grid"], columns) > TALK_RADIUS:
        raise SmokeFailure(f"the talk did not walk client B's merc up: {afar} -> {[a and a['grid'] for a in walked]}")
    afar["walked_to"] = walked[0]["grid"]
    afar["greeting"] = quote_text(opened[0])
    answer(probes[1], guard, opened[1]["conversation"], 0, timeout, escape=True)
    afar["left_with"] = "Esc"
    wait_conversations(probes, guard, lambda r: r[0]["conversation"] == 0 and r[0]["revision"] > opened[0]["revision"],
                       timeout, "the walked-up panel closed")
    return evidence


def check_panels(probes, guard, conversation, name, timeout):
    """Both clients draw stock's panel for the open conversation once its line
    is spoken: the NPC's nickname and big face, stock's six words and Done.
    Client A, who answers, gets the rows and Done; client B sees stock's busy
    look (the menu shaded, Done disabled)."""
    shown_panel(probes[0], guard, conversation, 1, timeout)
    records = conversations(probes, guard, time.monotonic() + timeout)
    panels = [record.get("panel") or {} for record in records]
    for index, panel in enumerate(panels):
        words = [row["word"] for row in panel.get("rows", [])]
        if not panel.get("shown") or panel.get("name") != name or words != STOCK_WORDS or \
                panel["done"]["word"] != "Done" or not panel.get("face", "").startswith("FACES\\b") or \
                not panel["face"].lower().endswith(".sti"):
            raise SmokeFailure(f"client {'AB'[index]} does not draw stock's panel for {name}: {panel}")
        box = panel["box"]
        inside = [panel["done"]["box"]] + [row["box"] for row in panel["rows"]]
        if any(part[0] < box[0] or part[1] < box[1] or part[2] > box[2] or part[3] > box[3] for part in inside):
            raise SmokeFailure(f"client {'AB'[index]}'s panel parts stand outside the panel: {panel}")
    if panels[0]["shaded"] or not all(row["enabled"] for row in panels[0]["rows"]) or not panels[0]["done"]["enabled"]:
        raise SmokeFailure(f"client A may answer but its panel is busy: {panels[0]}")
    if not panels[1]["shaded"] or any(row["enabled"] for row in panels[1]["rows"]) or panels[1]["done"]["enabled"]:
        raise SmokeFailure(f"client B may not answer but its panel offers it: {panels[1]}")
    return [{"box": panel["box"], "name": panel["name"], "face": panel["face"], "shaded": panel["shaded"]}
            for panel in panels]


def observer_click_refused(probes, guard, opened, timeout):
    """Client B clicks Friendly on its busy panel: no command leaves it and the
    conversation stays as it is."""
    before = conversations(probes, guard, time.monotonic() + timeout)
    converse(probes[1], guard, opened[1]["conversation"], 1, timeout, panel=before[1]["panel"])
    time.sleep(1.5)
    after = conversations(probes, guard, time.monotonic() + timeout)
    if after[1].get("outstanding") or last_command(after[1]) != last_command(before[1]) or \
            after[0]["revision"] != before[0]["revision"]:
        raise SmokeFailure(f"client B's click on its busy panel reached the authority: {before} -> {after}")
    return "client B's click on Friendly sent nothing"


def spoken_panels(probes, guard, conversation, timeout):
    """While the answer is spoken both clients shade the menu and show the
    subtitle box beside the panel (RenderTalkingMenu)."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        records = conversations(probes, guard, deadline)
        if any(record.get("conversation") != conversation for record in records):
            break
        panels = [record.get("panel") or {} for record in records]
        if all(record.get("speaking") for record in records) and \
                all(panel.get("shown") and panel.get("shaded") and panel["subtitle"]["shown"] and
                    not panel["done"]["enabled"] for panel in panels):
            return [panel["subtitle"]["box"] for panel in panels]
        time.sleep(0.1)
    raise SmokeFailure("the spoken answer never showed its subtitle on both clients' busy panels")


def screenshot(probes, guard, timeout):
    """One screenshot of each client's open panel, for a person to look at."""
    for probe in probes:
        reply = probe.receive(probe.send("SCREENSHOT"), ("screenshot", "error"), time.monotonic() + timeout, guard)
        if not reply.get("requested"):
            raise SmokeFailure(f"{probe.managed.name}: no screenshot was taken: {reply}")


def talk_to_npc(probes, guard, server, npc_profile, timeout, evidence=None, from_afar=False):
    """Walk A's selected merc to the NPC, open, answer friendly and leave.

    With `from_afar`, client B first talks to the NPC from beyond the talk
    radius while A's merc stands by (stock's walk-up, 11.8). Records progress
    into `evidence` as it goes, so a failure keeps its stage."""
    evidence = {} if evidence is None else evidence
    evidence["walks"] = []
    idle = wait_conversations(probes, guard, lambda r: r[0]["conversation"] == 0, timeout, "no open conversation")
    selected = tuple(idle[0]["selected"])
    npc = None
    # Somebody else may stand nearer at first (the kid next to Fatima), so up to
    # six walks, and a look at the talk target after the last one too.
    for walk in range(7):
        states = _states(probes, time.monotonic() + timeout, guard)
        if list(selected) not in states[0]["assigned"]:
            raise SmokeFailure("client A's selected merc is not one of its assigned actors")
        merc = find_actor(states[0], lambda a: (a["slot"], a["inc"]) == selected)
        npc = find_actor(states[0], lambda a: a["profile"] == npc_profile and a["life"] > 0)
        talk = conversations(probes, guard, time.monotonic() + timeout)[0]
        if npc and tuple(talk["talk_target"]) == (npc["slot"], npc["inc"]):
            break
        if walk == 6:
            raise SmokeFailure(f"profile {npc_profile} never became client A's talk target")
        # The team has not seen the NPC (stock fog), or it stands too far:
        # walk toward where it is, replicated if seen, else per the fixture log.
        where = npc or fixture_npc_position(server, npc_profile)
        if not merc or not where:
            raise SmokeFailure(f"profile {npc_profile} is not in the loaded sector")
        evidence["walks"].append(walk_into_talk_range(probes, guard, 0, merc, where, timeout, list(evidence["walks"])))
        # Line of sight (and so the public projection) updates after arrival.
        settle = time.monotonic() + 10
        while time.monotonic() < settle:
            talk = conversations(probes, guard, time.monotonic() + timeout)[0]
            if tuple(talk["talk_target"]) != (65535, 0) and talk["talk_target"][1]:
                break
            time.sleep(0.2)
    evidence["npc"] = [npc["slot"], npc["inc"]]
    wait_conversations(probes, guard, lambda r: tuple(r[0]["talk_target"]) == (npc["slot"], npc["inc"]),
                       timeout, "the NPC as client A's talk target")
    if from_afar:
        talk_from_afar(probes, guard, npc, timeout, evidence, fixture_views(server, npc_profile, npc["grid"]))
    # Client B cannot answer a conversation that does not exist; nor talk on
    # A's behalf: a click on the NPC only ever talks with B's own selected merc.
    for attempt in range(MAXIMUM_STALE_RETRIES):
        previous = last_command(conversations([probes[0]], guard, time.monotonic() + timeout)[0])
        talk_click(probes[0], guard, npc, timeout)
        if not order_sent(probes[0], guard, previous):
            continue  # the click ended somebody's line
        if command_outcome(probes[0], guard, previous, lambda r: r["conversation"] != 0, timeout) == "done":
            break
        evidence["stale_talk_retries"] = attempt + 1
        time.sleep(0.3)
    else:
        raise SmokeFailure("talk stayed stale through every retry")
    opened = wait_conversations(
        probes, guard, lambda r: r[0]["conversation"] != 0 and not r[0]["speaking"], timeout, "the opened panel")
    evidence["greeting"] = quote_text(opened[0])
    if (opened[0]["npc_profile"], tuple(opened[0]["merc"]), tuple(opened[0]["npc"])) != \
            (npc_profile, selected, (npc["slot"], npc["inc"])):
        raise SmokeFailure(f"the panel opened for the wrong pair: {opened[0]}")
    if not opened[0]["answerable"] or opened[1]["answerable"]:
        raise SmokeFailure("only the initiating player may answer the conversation")
    evidence["panels"] = check_panels(probes, guard, opened[0]["conversation"], "Fatima", timeout)
    screenshot(probes, guard, timeout)
    evidence["observer_answer_refused"] = observer_click_refused(probes, guard, opened, timeout)
    answer(probes[0], guard, opened[0]["conversation"], 1, timeout)
    evidence["spoken_panels"] = spoken_panels(probes, guard, opened[0]["conversation"], timeout)
    answered = wait_conversations(
        probes, guard, lambda r: r[0]["revision"] > opened[0]["revision"] and r[0]["conversation"] ==
        opened[0]["conversation"] and not r[0]["speaking"] and quote_text(r[0]) != evidence["greeting"],
        timeout, "Fatima's friendly answer")
    evidence["friendly_answer"] = quote_text(answered[0])
    answer(probes[0], guard, answered[0]["conversation"], 0, timeout)
    wait_conversations(probes, guard, lambda r: r[0]["conversation"] == 0 and r[0]["revision"] > answered[0]["revision"],
                       timeout, "the closed panel")
    evidence["closed"] = True
    return evidence


GIVE_ROW = 4


def give_from_panel(probes, guard, npc, merc, timeout, evidence):
    """Stock's Give row (Interface Dialogue.cpp): client A talks to the NPC and
    clicks Give once the line is spoken; the panel closes on both clients and
    the talking merc's inventory panel opens on A only, ready for the item."""
    for _ in range(MAXIMUM_STALE_RETRIES):
        previous = last_command(conversations([probes[0]], guard, time.monotonic() + timeout)[0])
        talk_click(probes[0], guard, npc, timeout)
        if not order_sent(probes[0], guard, previous):
            continue  # the click ended somebody's line
        if command_outcome(probes[0], guard, previous, lambda r: r["conversation"] != 0, timeout) == "done":
            break
        time.sleep(0.5)
    else:
        raise SmokeFailure("talking to the NPC for Give stayed stale")
    opened = wait_conversations(probes, guard, lambda r: r[0]["conversation"] != 0, timeout, "the panel for Give")
    if tuple(opened[0]["merc"]) != merc:
        raise SmokeFailure(f"the panel for Give opened for merc {opened[0]['merc']}, not {list(merc)}")
    deadline = time.monotonic() + timeout
    while True:
        record = conversations([probes[0]], guard, deadline)[0]
        panel = record.get("panel") or {}
        if record.get("conversation") != opened[0]["conversation"]:
            raise SmokeFailure(f"the panel for Give closed before Give was offered: {record}")
        if panel.get("shown") and panel["rows"][GIVE_ROW]["enabled"]:
            break
        if time.monotonic() > deadline:
            raise SmokeFailure(f"client A's panel never offered Give: {panel}")
        time.sleep(0.2)
    row = panel["rows"][GIVE_ROW]
    if row["word"] != STOCK_WORDS[GIVE_ROW]:
        raise SmokeFailure(f"row {GIVE_ROW} is not stock's Give: {row}")
    previous = last_command(record)
    point = centre(row["box"])
    mouse_at(probes[0], guard, deadline, *point)
    click(probes[0], guard, deadline, *point, "LEFT")
    if command_outcome(probes[0], guard, previous, lambda r: r["conversation"] == 0, timeout) != "done":
        raise SmokeFailure("Give did not close the panel")
    wait_conversations(probes, guard, lambda r: r[0]["conversation"] == 0, timeout, "the panel closed by Give")
    shown = wait_inventory_ui(probes[0], guard, lambda ui: ui["open"] and tuple(ui["actor"]) == merc, timeout,
                              "the talking merc's inventory panel, opened by Give")
    if inventory_ui(probes[1], guard, timeout)["open"]:
        raise SmokeFailure("Give opened an inventory panel on the observing client too")
    evidence["give_row"] = {"word": row["word"], "box": row["box"], "inventory_opened_for": list(merc),
                            "observer_inventory_opened": False}
    return shown


def letter_holder(state):
    """(actor identity, slot) of the one owned object of `item`, or None."""
    found = [(tuple(inventory["actor"]), slot["slot"]) for inventory in state.get("inventories", [])
             for slot in inventory["slots"] if slot.get("item") == LETTER]
    return found[0] if len(found) == 1 else None


def inventory_ui(probe, guard, timeout):
    request = probe.send("INVENTORY_UI")
    return probe.receive(request, "inventory_ui", time.monotonic() + timeout, guard)


def wait_inventory_ui(probe, guard, predicate, timeout, what):
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        last = inventory_ui(probe, guard, timeout)
        if last["ready"] and predicate(last):
            return last
        time.sleep(0.1)
    raise SmokeFailure(f"inventory never showed {what}; last={last}")


def give_letter(probes, guard, timeout, evidence):
    """Client A gives Enrico's letter the stock way: it talks to Fatima and
    clicks Give, which opens its inventory (11.27a), holds the letter and clicks
    Fatima with it (stock's item cursor, 11.12). A stale retry opens the
    inventory with ` instead."""
    holder = letter_holder(_states(probes, time.monotonic() + timeout, guard)[0])
    if not holder:
        raise SmokeFailure("client A does not hold exactly one letter")
    (slot_id, incarnation), source = holder
    evidence["letter_slot"] = source
    def letter_gone(_record):
        return letter_holder(_states(probes[:1], time.monotonic() + timeout, guard)[0]) is None
    for attempt in range(MAXIMUM_STALE_RETRIES):
        closed = wait_inventory_ui(probes[0], guard, lambda ui: not ui["open"] and ui["outstanding"] == 0 and
                                   tuple(ui["actor"]) == (slot_id, incarnation), timeout,
                                   "the closed inventory of the holder")
        steps = [(2, source, lambda ui: ui["open"] and ui["source"] == source, "the letter as the selected source")]
        if attempt == 0:
            fatima = find_actor(_states(probes[:1], time.monotonic() + timeout, guard)[0],
                                lambda a: a["profile"] == FATIMA and a["life"] > 0)
            if not fatima:
                raise SmokeFailure("client A does not see Fatima to give her the letter")
            give_from_panel(probes, guard, fatima, (slot_id, incarnation), timeout, evidence)
        else:
            steps.insert(0, (1, 0xFFFF, lambda ui: ui["open"], "the open inventory"))
        for action, slot, predicate, what in steps:
            request = probes[0].send("INVENTORY_INPUT", action, slot_id, incarnation, slot, closed["inventory_revision"])
            reply = probes[0].receive(request, "inventory_input", time.monotonic() + timeout, guard)
            if not reply.get("queued"):
                raise SmokeFailure(f"inventory input {action} was not queued: {reply}")
            wait_inventory_ui(probes[0], guard, predicate, timeout, what)
        previous = last_command(conversations([probes[0]], guard, time.monotonic() + timeout)[0])
        # Stock's item cursor gives by a click on the NPC (11.12): put the camera
        # on Fatima so her body shows above the open panel (test plumbing).
        fatima = find_actor(_states(probes[:1], time.monotonic() + timeout, guard)[0],
                            lambda a: a["profile"] == FATIMA and a["life"] > 0)
        if fatima:
            probes[0].receive(probes[0].send("CENTER", fatima["grid"]), ("center", "error"),
                              time.monotonic() + timeout, guard)
        for _ in range(MAXIMUM_STALE_RETRIES):
            request = probes[0].send("GIVE_INPUT", slot_id, incarnation, source, closed["inventory_revision"])
            reply = probes[0].receive(request, "give_input", time.monotonic() + timeout, guard)
            if not reply.get("queued"):
                raise SmokeFailure(f"the give key was not queued: {reply}")
            evidence["give_target"] = reply["target"]
            if order_sent(probes[0], guard, previous):
                break
            evidence["clicks_without_an_order"] = evidence.get("clicks_without_an_order", 0) + 1
            probes[0].receive(probes[0].send("SCREENSHOT"), ("screenshot", "error"), time.monotonic() + timeout, guard)
        if command_outcome(probes[0], guard, previous, letter_gone, timeout) == "done":
            break
        evidence["stale_give_retries"] = attempt + 1
        time.sleep(0.3)
    else:
        raise SmokeFailure("the give stayed stale through every retry")
    evidence["letter_given"] = True
    reaction = wait_conversations(probes, guard, lambda r: r[0]["conversation"] != 0 and r[0]["npc_profile"] == FATIMA,
                                  timeout, "Fatima's reaction to the letter")
    evidence["letter_reaction"] = quote_text(reaction[0])
    return evidence


def wait_npc_settled(server, npc_profile, timeout, quiet=4.0):
    """Fixture position of the NPC once it has not changed for `quiet` seconds."""
    deadline = time.monotonic() + timeout
    last, since = fixture_npc_position(server, npc_profile), time.monotonic()
    while time.monotonic() < deadline:
        now = fixture_npc_position(server, npc_profile)
        if now != last:
            last, since = now, time.monotonic()
        elif time.monotonic() - since >= quiet:
            return last
        time.sleep(0.2)
    raise SmokeFailure(f"profile {npc_profile} never stood still")


def follow_npc_once(probes, guard, server, npc_profile, timeout, evidence):
    """After "Follow me": the giver (no longer locked by its spent give) walks
    up to the NPC, and the stock PC-near trigger moves the NPC on."""
    wait_conversations(probes, guard, lambda r: r[0]["conversation"] == 0, timeout, "the letter conversation ending")
    waiting = wait_npc_settled(server, npc_profile, timeout)
    evidence["lead_waypoint"] = waiting["grid"]
    state = _states(probes, time.monotonic() + timeout, guard)[0]
    selected = tuple(conversations(probes[:1], guard, time.monotonic() + timeout)[0]["selected"])
    merc = find_actor(state, lambda a: (a["slot"], a["inc"]) == selected)
    if not merc:
        raise SmokeFailure("the giver is not in the replicated sector")
    evidence["followed_to"] = walk_into_talk_range(probes, guard, 0, merc, waiting, timeout)
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        now = fixture_npc_position(server, npc_profile)
        if now and now["grid"] != waiting["grid"]:
            evidence["led_on"] = True
            return evidence
        time.sleep(0.2)
    raise SmokeFailure(f"profile {npc_profile} did not move on when the giver came near")


TRAVERSE_EAST = 5  # QUOTE_ACTION_ID_TRAVERSE_EAST
CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"


def npc_lead(server, npc_profile):
    """The test host's latest scripted-lead line for the NPC, as a dict."""
    prefix = f"[co-op entry test] npc-lead {npc_profile} "
    lines = [line for line in log_text(server).splitlines() if line.startswith(prefix)]
    if not lines:
        return None
    return {key: int(value) for key, value in (part.split("=", 1) for part in lines[-1][len(prefix):].split())}


def follow_into_a10(probes, guard, server, clients, run, timeout, evidence):
    """Fatima's lead ends at A9's east side tagged to traverse east: the squad
    returns to the map, travels to A10 and enters it, and she must be there."""
    evidence["waypoints"] = []
    for _ in range(6):
        waiting = wait_npc_settled(server, FATIMA, timeout)
        lead = npc_lead(server, FATIMA)
        if lead and lead["action"] == TRAVERSE_EAST:
            break
        # Each waypoint waits for a merc within twice the talk radius.
        state = _states(probes, time.monotonic() + timeout, guard)[0]
        selected = tuple(conversations(probes[:1], guard, time.monotonic() + timeout)[0]["selected"])
        merc = find_actor(state, lambda a: (a["slot"], a["inc"]) == selected)
        evidence["waypoints"].append([waiting["grid"], walk_into_talk_range(probes, guard, 0, merc, waiting, timeout)])
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline:
            lead = npc_lead(server, FATIMA)
            if lead and (lead["action"] == TRAVERSE_EAST or lead["grid"] != waiting["grid"]):
                break
            time.sleep(0.2)
    else:
        raise SmokeFailure("Fatima was never tagged to traverse east")
    evidence["traverse_east_at"] = lead["grid"]
    checkpoints = log_text(server).count(CHECKPOINT_MARKER)
    evidence["a9_return"] = return_from_secured_sector(probes, guard, server, timeout)
    wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
    guard = qualification_guard(server, clients, planned_reconnects=1)
    probes = [_Probe(client) for client in clients]
    probes = travel_and_enter_a10(probes, guard, server, clients, run, timeout, evidence)
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        lead = npc_lead(server, FATIMA)
        if lead and lead["grid"] != evidence["traverse_east_at"]:
            break
        time.sleep(0.3)
    else:
        raise SmokeFailure("Fatima did not arrive in A10 with the squad")
    evidence["a10_fatima"] = lead
    return probes, guard


CARLOS = 58
HIDEOUT_ACCEPTED = "[dedicated] hideout traversal accepted to (10,1,1)"


def follow_to_hideout(probes, guard, server, clients, timeout, evidence):
    """In A10: keep up with Fatima's waypoints and close every conversation an
    NPC opens (only its merc's owner may answer) until her hideout action asks
    the runtime to take the squad down; then require the checkpointed
    traversal, the peaceful basement entry and Carlos's welcome on both."""
    evidence["a10_lines"] = []
    deadline = time.monotonic() + 3 * timeout
    last_lead, since = None, time.monotonic()
    # The worlds already playable, counted before each look for the
    # acceptance: the counts in hand when it shows predate it, and so the
    # basement's world, however long a walk or an answer below took (a slow
    # walk once let the server reach the basement before the count).
    counts = tactical_counts(server, clients)
    while True:
        latest = tactical_counts(server, clients)
        if HIDEOUT_ACCEPTED in log_text(server):
            break
        counts = latest
        if time.monotonic() > deadline:
            raise SmokeFailure(f"the hideout traversal never started; Fatima={npc_lead(server, FATIMA)}")
        records = conversations(probes, guard, time.monotonic() + timeout)
        if not all(record["ready"] for record in records):
            # A replica without a ready world (e.g. a native world change that
            # bypassed co-op) cannot follow; the deadline reports it.
            time.sleep(0.3)
            continue
        if records[0]["conversation"]:
            if not records[0]["speaking"]:
                text = quote_text(records[0])
                if not evidence["a10_lines"] or evidence["a10_lines"][-1][:2] != [records[0]["npc_profile"], text]:
                    evidence["a10_lines"].append([records[0]["npc_profile"], text, panel_seen(records[0])])
                answering = [index for index, record in enumerate(records) if record["answerable"]]
                if answering:
                    time.sleep(1.0)
                    again = conversations(probes, guard, time.monotonic() + timeout)
                    if again[0]["conversation"] == records[0]["conversation"] and not again[0]["speaking"] and \
                            quote_text(again[0]) == text:
                        answer(probes[answering[0]], guard, records[0]["conversation"], 0, timeout)
            time.sleep(0.3)
            continue
        lead = npc_lead(server, FATIMA)
        if lead != last_lead:
            last_lead, since = lead, time.monotonic()
        if lead and time.monotonic() - since > 4 and lead["distance"] > 4:
            state = _states(probes, time.monotonic() + timeout, guard)[0]
            selected = tuple(conversations(probes[:1], guard, time.monotonic() + timeout)[0]["selected"])
            merc = find_actor(state, lambda a: (a["slot"], a["inc"]) == selected)
            where = find_actor(state, lambda a: a["profile"] == FATIMA) or {"grid": lead["grid"], "level": 0}
            try:
                evidence.setdefault("a10_walks", []).append(walk_into_talk_range(probes, guard, 0, merc, where, timeout))
            except SmokeFailure as error:
                evidence.setdefault("a10_walk_failures", []).append(str(error))
            since = time.monotonic()
        time.sleep(0.3)
    evidence["hideout_accepted"] = True
    guard = qualification_guard(server, clients, planned_reconnects=2)
    wait_for_marker(server, "[dedicated] exit-grid group relocated to (10,1,1)", timeout)
    wait_for_marker(server, "[dedicated] peaceful sector entered (10,1,1)", timeout)
    wait_tactical(server, clients, counts, timeout)
    wait_for_marker(server, "[dedicated] hideout scene started: welcome", timeout)
    probes = [_Probe(client) for client in clients]
    evidence["basement_entered"] = True
    welcome = wait_conversations(probes, guard, lambda r: r[0]["conversation"] != 0 and r[0]["npc_profile"] == CARLOS,
                                 timeout, "Carlos's welcome in the basement")
    evidence["carlos_welcome"] = quote_text(welcome[0])
    return probes, guard


FACT_MIGUEL_READ_LETTER = 23


def fixture_fact(server, fact):
    """The test host's latest value for one logged Omerta fact, or None."""
    lines = [line for line in log_text(server).splitlines() if line.startswith("[co-op entry test] facts ")]
    if not lines:
        return None
    values = dict(part.split("=", 1) for part in lines[-1][len("[co-op entry test] facts "):].split())
    return values.get(str(fact)) == "1"


def miguel_reads_letter(probes, guard, server, timeout, evidence):
    """The basement conversations play through on their own (each NPC line
    opens, is spoken on both replicas and closes); Fatima hands Miguel the
    letter NPC to NPC and he reads it, setting FACT_MIGUEL_READ_LETTER."""
    evidence["basement_lines"] = []
    deadline = time.monotonic() + 2 * timeout
    while not fixture_fact(server, FACT_MIGUEL_READ_LETTER):
        if time.monotonic() > deadline:
            raise SmokeFailure(f"Miguel never read the letter; lines={evidence['basement_lines']}")
        records = conversations(probes, guard, time.monotonic() + timeout)
        if all(record["ready"] for record in records) and records[0]["conversation"]:
            line = [records[0]["npc_profile"], quote_text(records[0])]
            if line[1] and (not evidence["basement_lines"] or evidence["basement_lines"][-1][:2] != line):
                evidence["basement_lines"].append(line + [panel_seen(records[0])])
        time.sleep(0.3)
    evidence["miguel_read_letter"] = True
    return evidence


def settle_basement(probes, guard, timeout, evidence, quiet=6.0):
    """Close every idle panel left open (a scripted NPC-to-NPC scene may be
    closed by any player) until no conversation has been open for `quiet`."""
    evidence["closed_panels"] = []
    deadline = time.monotonic() + 2 * timeout
    since = time.monotonic()
    idle_key, idle_since = None, None
    while time.monotonic() - since < quiet:
        if time.monotonic() > deadline:
            raise SmokeFailure("the basement conversations never settled")
        records = conversations(probes, guard, time.monotonic() + timeout)
        if not all(record["ready"] for record in records):
            time.sleep(0.3)
            continue
        if not records[0]["conversation"]:
            idle_key = None
            time.sleep(0.3)
            continue
        since = time.monotonic()
        key = (records[0]["revision"], records[0]["speaking"])
        if key != idle_key:
            idle_key, idle_since = key, time.monotonic()
        answering = [index for index, record in enumerate(records) if record["answerable"]]
        if not records[0]["speaking"] and answering and time.monotonic() - idle_since > 2:
            closer = answering[-1]
            panel = records[closer].get("panel") or {}
            # Done comes once the player has heard the line, which can take longer than the server's own reckoning.
            if panel.get("shown") and not panel["done"]["enabled"] and time.monotonic() - idle_since < 30:
                time.sleep(0.3)
                continue
            # An NPC-to-NPC scene offers only Done: the rows stay shaded.
            if records[0].get("npc_source") and panel.get("shown") and \
                    (not panel["shaded"] or any(row["enabled"] for row in panel["rows"]) or not panel["done"]["enabled"]):
                raise SmokeFailure(f"an NPC-to-NPC scene's panel must offer only Done: {panel}")
            evidence["closed_panels"].append([records[0]["npc_profile"], records[0]["merc_profile"],
                                              records[0].get("npc_source"), closer, quote_text(records[0]),
                                              panel_seen(records[closer])])
            answer(probes[closer], guard, records[0]["conversation"], 0, timeout)
            idle_key = None
        time.sleep(0.3)
    return evidence


IRA = 59


def attempt_recruit(probes, guard, server, recruiter, npc_profile, timeout, evidence):
    """One stock recruitment attempt by `recruiter`'s selected merc: walk up,
    K, answer 4. True once the NPC is on the player team with one owner;
    False after a stock refusal (the panel is then closed)."""
    probe = probes[recruiter]
    states = _states(probes, time.monotonic() + timeout, guard)
    selected = tuple(conversations([probe], guard, time.monotonic() + timeout)[0]["selected"])
    merc = find_actor(states[recruiter], lambda a: (a["slot"], a["inc"]) == selected)
    npc = find_actor(states[recruiter], lambda a: a["profile"] == npc_profile and a["life"] > 0)
    where = npc or fixture_npc_position(server, npc_profile)
    if not merc or not where:
        raise SmokeFailure(f"profile {npc_profile} or the recruiter is not in the sector")
    attempt = {"client": recruiter, "merc": list(selected), "walks": []}
    evidence.setdefault("recruit_attempts", []).append(attempt)
    # K addresses the nearest NPC: stand only where the recruit is strictly the
    # nearest visible NPC (Miguel and others stand close to Ira).
    for _ in range(6):
        state = _states(probes, time.monotonic() + timeout, guard)[recruiter]
        columns = state["columns"]
        others = [a["grid"] for a in state["actors"] if a["team"] != 0 and a["profile"] and a["profile"] != npc_profile
                  and a["life"] > 0 and a["level"] == where["level"]]
        def squared(a, b):
            return (a // columns - b // columns) ** 2 + (a % columns - b % columns) ** 2
        ambiguous = [tile for tile in talk_tiles(state, merc, where)
                     if any(squared(tile, other) <= squared(tile, where["grid"]) for other in others)]
        try:
            attempt["walks"].append(walk_into_talk_range(probes, guard, recruiter, merc, where, timeout,
                                                         list(attempt["walks"]) + ambiguous))
        except SmokeFailure:
            # No unambiguous tile was reachable: try the rest, checking the
            # talk target after each walk as before.
            attempt["walks"].append(walk_into_talk_range(probes, guard, recruiter, merc, where, timeout,
                                                         list(attempt["walks"])))
        time.sleep(1.0)
        target = conversations([probe], guard, time.monotonic() + timeout)[0]["talk_target"]
        if npc and tuple(target) == (npc["slot"], npc["inc"]):
            break
        states = _states(probes, time.monotonic() + timeout, guard)
        merc = find_actor(states[recruiter], lambda a: (a["slot"], a["inc"]) == selected)
        npc = find_actor(states[recruiter], lambda a: a["profile"] == npc_profile and a["life"] > 0) or npc
    else:
        raise SmokeFailure(f"profile {npc_profile} never became the nearest talk target")
    for _ in range(MAXIMUM_STALE_RETRIES):
        previous = last_command(conversations([probe], guard, time.monotonic() + timeout)[0])
        talk_click(probe, guard, npc, timeout)
        if command_outcome(probe, guard, previous, lambda r: r["conversation"] != 0, timeout) == "done":
            break
        time.sleep(0.5)
    else:
        raise SmokeFailure("talking to the recruit stayed stale")
    opened = wait_conversations(probes, guard, lambda r: r[0]["conversation"] != 0 and not r[0]["speaking"] and
                                r[0]["npc_profile"] == npc_profile, timeout, "the recruit's panel")
    attempt["greeting"] = quote_text(opened[0])
    answer(probe, guard, opened[0]["conversation"], 4, timeout)
    deadline = time.monotonic() + timeout
    attempt["lines"] = []
    while time.monotonic() < deadline:
        records = conversations(probes, guard, time.monotonic() + timeout)
        states = _states(probes, time.monotonic() + timeout, guard)
        joined = [find_actor(state, lambda a: a["profile"] == npc_profile and a["team"] == 0) for state in states]
        if all(joined):
            identity = [joined[0]["slot"], joined[0]["inc"]]
            owners = [index for index, state in enumerate(states) if identity in state["assigned"]]
            if len(owners) == 1:
                evidence["recruited"] = {"actor": identity, "owner": owners[0], "recruiter": attempt["merc"]}
                return True
        if all(record["ready"] for record in records) and records[0]["conversation"]:
            line = quote_text(records[0])
            if line and attempt["lines"][-1:] != [line]:
                attempt["lines"].append(line)
            answering = [index for index, record in enumerate(records) if record["answerable"]]
            if not records[0]["speaking"] and answering and records[0]["revision"] > opened[0]["revision"]:
                time.sleep(3)
                again = conversations(probes, guard, time.monotonic() + timeout)
                still = [find_actor(state, lambda a: a["profile"] == npc_profile and a["team"] == 0)
                         for state in _states(probes, time.monotonic() + timeout, guard)]
                if not all(still) and again[0]["conversation"] == records[0]["conversation"] and \
                        not again[0]["speaking"] and again[0]["revision"] == records[0]["revision"]:
                    # A stock refusal ("I'm not sure of you"): close and let
                    # another merc try, as a player would.
                    answer(probes[answering[0]], guard, records[0]["conversation"], 0, timeout)
                    wait_conversations(probes, guard, lambda r: r[0]["conversation"] == 0, timeout, "the closed refusal")
                    return False
        time.sleep(0.4)
    raise SmokeFailure(f"the recruit attempt neither succeeded nor ended; lines={attempt['lines']}")


def recruit_npc(probes, guard, server, npc_profile, timeout, evidence):
    """Recruit the NPC with the first merc the stock rules accept: each of the
    acting player's mercs in turn (Tab), then the other player's."""
    for recruiter in (0, 1):
        assigned = _states(probes, time.monotonic() + timeout, guard)[recruiter]["assigned"]
        for _ in range(len(assigned)):
            if attempt_recruit(probes, guard, server, recruiter, npc_profile, timeout, evidence):
                return evidence
            before = tuple(conversations([probes[recruiter]], guard, time.monotonic() + timeout)[0]["selected"])
            request = probes[recruiter].send("SELECT_NEXT_INPUT")
            if not probes[recruiter].receive(request, "select_next_input", time.monotonic() + timeout, guard).get("queued"):
                raise SmokeFailure("Tab was not queued")
            deadline = time.monotonic() + timeout
            while tuple(conversations([probes[recruiter]], guard, deadline)[0]["selected"]) == before:
                if time.monotonic() > deadline:
                    raise SmokeFailure("Tab did not select another merc")
                time.sleep(0.2)
    raise SmokeFailure(f"profile {npc_profile} refused every merc; attempts={evidence.get('recruit_attempts')}")


NATIVE_TRAIN_TOWN = 48  # Strategic/Assignments.h: ON_DUTY is 40, TRAIN_TOWN 48
LEAVE_ACCEPTED = "[dedicated] leave-hideout traversal accepted to (10,1,0)"


def exit_cursor(probe, guard, deadline, grid):
    """The camera on an exit tile and the mouse on it: stock's exit cursor."""
    from full_engine_coop_installed_cursor import EXIT_GRID, mouse_at, wait_cursor
    reply = probe.receive(probe.send("CENTER", grid), ("center", "error"), deadline, guard)
    if reply.get("kind") != "center" or not reply.get("centred"):
        raise SmokeFailure(f"the camera could not be put on the exit tile: {reply}")
    until = min(deadline, time.monotonic() + 15)
    while time.monotonic() < until:
        reply = probe.receive(probe.send("GRID_POINT", grid), ("grid_point", "error"), deadline, guard)
        if reply.get("found"):
            point = tuple(reply["point"])
            mouse_at(probe, guard, deadline, *point)
            wait_cursor(probe, guard, deadline, EXIT_GRID)
            return list(point)
        time.sleep(0.2)
    raise SmokeFailure(f"the exit tile {grid} never showed on the map view")


def basement_exit_menu(probes, guard, server, timeout, evidence):
    """Before Ira is recruited (her recruitment makes Miguel send the squad up
    at once, stock's NPC_ACTION_LEAVE_HIDEOUT): a click on the basement's exit
    tile up to A10, from where the merc stands, opens stock's "Exiting Sector"
    menu for that tile with "Go to Sector", and its Cancel closes it with
    nothing sent and no walk (11.26)."""
    exits = exit_grids(server, (10, 1, 0))
    if not exits:
        raise SmokeFailure("the basement lists no exit grid up to A10")
    source = exits[-1][0]
    selected = conversations(probes[:1], guard, time.monotonic() + timeout)[0]["selected"]

    def merc_grid():
        state = _states(probes[:1], time.monotonic() + timeout, guard)[0]
        actor = find_actor(state, lambda a: [a["slot"], a["inc"]] == list(selected))
        return actor["grid"] if actor else None
    before = merc_grid()
    taken = ("[dedicated] exit-grid traversal accepted to (10,1,0)", LEAVE_ACCEPTED)
    deadline = time.monotonic() + timeout
    point, menu = open_exit_menu(probes[0], guard, deadline, source,
                                 lambda: any(marker in log_text(server) for marker in taken))
    press_exit_button(probes[0], guard, deadline, menu, "cancel")
    until = min(deadline, time.monotonic() + 15)
    while time.monotonic() < until:
        ui = _ui(probes[0], deadline, guard)
        if (ui.get("ready") is True and not ui["menu"]["shown"] and not ui["exit_armed"] and
                not ui["exit_walking"]):
            break
        time.sleep(0.1)
    else:
        raise SmokeFailure("the exit menu's Cancel did not close it")
    time.sleep(1.5)
    if any(marker in log_text(server) for marker in taken):
        raise SmokeFailure("the exit menu's Cancel took the squad up")
    if merc_grid() != before:
        raise SmokeFailure("the exit menu's Cancel moved the merc")
    evidence["basement_exit_menu"] = {"tile": source, "point": list(point), "merc_grid": before,
                                      "rect": menu["menu"]["rect"], "ok": menu["menu"]["ok"],
                                      "cancel": menu["menu"]["cancel"], "options": menu["menu"]["options"]}


def settle_recruit_lines(probes, guard, server, timeout, evidence, quiet=4.0):
    """Ira's lines after she joins hold stock's talk panel up, and over it the
    map shows only stock's arrow and takes no clicks (11.27a), as in stock.
    Wait for it to close: Miguel's leave-hideout action closes it when the
    line ends and takes the squad up; a panel left idle is closed with Done,
    as a player would. Returns how the basement scene ended."""
    lines = evidence.setdefault("recruit_lines_after", [])
    deadline = time.monotonic() + 2 * timeout
    since = time.monotonic()
    idle_key, idle_since = None, None
    while time.monotonic() - since < quiet:
        if LEAVE_ACCEPTED in log_text(server):
            return "leave-hideout"
        if time.monotonic() > deadline:
            raise SmokeFailure(f"the recruit's last panel never closed; lines={lines}")
        try:
            records = conversations(probes, guard, time.monotonic() + timeout)
        except SmokeFailure:
            if LEAVE_ACCEPTED in log_text(server):
                return "leave-hideout"
            raise
        if not all(record["ready"] for record in records) or not records[0]["conversation"]:
            idle_key = None
            time.sleep(0.3)
            continue
        since = time.monotonic()
        line = quote_text(records[0])
        if line and lines[-1:] != [line]:
            lines.append(line)
        key = (records[0]["revision"], records[0]["speaking"])
        if key != idle_key:
            idle_key, idle_since = key, time.monotonic()
        answering = [index for index, record in enumerate(records) if record["answerable"]]
        if not records[0]["speaking"] and answering and time.monotonic() - idle_since > 2:
            answer(probes[answering[-1]], guard, records[0]["conversation"], 0, timeout)
            idle_key = None
        time.sleep(0.3)
    return "closed"


def leave_basement(probes, guard, server, clients, timeout, evidence):
    """Take the basement's exit grid up to A10 with stock's exit arrows: the
    checkpointed exit-grid traversal back to the surface. Ira's last panel
    closes first; Miguel then usually sends the squad up himself (stock's
    leave-hideout action). Otherwise the mouse on the exit tile must show
    stock's exit cursor (the client reads the basement map's exit table); the
    click there, from where the merc stands, opens stock's "Exiting Sector"
    menu, and its OK walks the merc onto the tile and takes the exit for the
    squad on arrival (11.26)."""
    exits = exit_grids(server, (10, 1, 0))
    if not exits:
        raise SmokeFailure("the basement lists no exit grid up to A10")
    source, landing = exits[-1]
    evidence["basement_exit"] = {"source": source, "landing": landing}
    selected = conversations(probes[:1], guard, time.monotonic() + timeout)[0]["selected"]
    counts = tactical_counts(server, clients)
    checkpoints = log_text(server).count(CHECKPOINT_MARKER)
    evidence["recruit_scene_ended_by"] = settle_recruit_lines(probes, guard, server, timeout, evidence)
    # Coming near the exit can also make Miguel send the squad up himself
    # (stock NPC_ACTION_LEAVE_HIDEOUT, deferred to the co-op traversal), so
    # the menu's walk may end in his traversal; whichever comes first takes
    # the squad up.
    exit_accepted = "[dedicated] exit-grid traversal accepted to (10,1,0)"
    if LEAVE_ACCEPTED not in log_text(server):
        try:
            evidence["basement_exit_cursor"] = exit_cursor(probes[0], guard, time.monotonic() + timeout, source)
            state = _states(probes[:1], time.monotonic() + timeout, guard)[0]
            walker = find_actor(state, lambda a: [a["slot"], a["inc"]] == list(selected))
            walk = walker is None or walker["grid"] != source
            evidence["basement_exit_walk"] = walk
            deadline = time.monotonic() + timeout
            evidence["basement_exit_point"] = list(click_exit(probes[0], guard, deadline, source,
                                                              lambda: exit_accepted in log_text(server), walk=walk))
        except SmokeFailure:
            if LEAVE_ACCEPTED not in log_text(server):
                raise
    until = time.monotonic() + timeout
    while time.monotonic() < until:
        text = log_text(server)
        if exit_accepted in text or LEAVE_ACCEPTED in text:
            break
        time.sleep(0.2)
    else:
        raise SmokeFailure("neither the exit clicks nor Miguel took the squad up from the basement")
    evidence["basement_left_by"] = "exit-grid" if exit_accepted in log_text(server) else "leave-hideout"
    guard = qualification_guard(server, clients, planned_reconnects=3)
    wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
    wait_for_marker(server, "[dedicated] exit-grid group relocated to (10,1,0)", timeout)
    wait_tactical(server, clients, counts, timeout)
    evidence["left_basement"] = True
    return [_Probe(client) for client in clients], guard


def travel_to_a9(probes, guard, timeout, evidence):
    """On the map, the non-leader orders the selected group A10 -> A9 with
    stock's mouse plot (S5b: a click on A10, then two on A9); the leader runs
    time until it arrives, then pauses."""
    initial = wait_shared(probes, guard, timeout, lambda snapshot: snapshot["campaign"][0]["phase"] == 2)
    leader = next(index for index, value in enumerate(initial["campaign"]) if value["local_leader"])
    follower = 1 - leader
    deadline = time.monotonic() + timeout
    selected = wait_ui(probes[follower], deadline, guard, lambda value: value["ready"] and value["enabled"] and
                       value["selected"] != [0, 0] and not value["action_pending"] and not value["decision"])
    identity = selected["selected"]
    evidence["a9_plot"], _ = order_travel(probes[follower], selected, [10, 1], [9, 1], deadline, guard)
    _, running = apply_time(probes[leader], 4, time.monotonic() + timeout, guard)
    arrived = wait_shared(probes, guard, timeout, lambda snapshot: (lambda group: group["x"] == 9 and not group["between"])(
        group_with_id(snapshot, identity)) and not snapshot["campaign"][0]["arrival"]["decision"])
    apply_time(probes[leader], 1, time.monotonic() + timeout, guard, running["time_result"]["request_id"])
    evidence["a9_group"] = identity
    return arrived


def militia_in_omerta(probes, guard, server, clients, timeout, evidence):
    """Back on the map the squad walks to A9. The installed 1.13 data places no
    militia-training facility in Omerta (A9/A10; the first is Drassen), so
    stock's basic check fails: every merc's militia box shows Train grey, and
    nothing is sent or charged (S2f: stock's assignment menu gives the orders;
    the O key is gone). The paid path needs a militia town and is left to the
    campaign's Drassen leg."""
    latest = max(_secured_marker_sectors(server))
    checkpoints = log_text(server).count(CHECKPOINT_MARKER)
    evidence["surface_return"] = return_from_secured_sector(probes, guard, server, timeout, previous=latest - 1)
    wait_count(server, CHECKPOINT_MARKER, checkpoints + 1, timeout)
    guard = qualification_guard(server, clients, planned_reconnects=4)
    probes = [_Probe(client) for client in clients]
    travel_to_a9(probes, guard, timeout, evidence)
    before = shared_balance(probes, guard, timeout)
    evidence["militia_attempts"] = []
    members = next(group for group in paired_query(probes, "GROUPS", "groups", time.monotonic() + timeout, guard)[0]["groups"]
                   if [group["slot"], group["inc"]] == evidence["a9_group"])["members"]
    for member in members:
        actor = [member["slot"], member["inc"]]
        receipt = order_by_menu(probes[0], guard, timeout, actor, TRAIN_MILITIA)
        evidence["militia_attempts"].append([actor, "offered" if receipt else "not offered"])
        if receipt is not None:
            raise SmokeFailure(f"Omerta has no militia facility; stock's menu must not offer the training: {receipt}")
    after = shared_balance(probes, guard, timeout)
    if after != before:
        raise SmokeFailure(f"militia boxes without an order changed the balance {before} -> {after}")
    evidence["omerta_militia_refused_without_charge"] = True
    return probes, guard


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("NPC dialogue probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-npc-dialogue-"))
    print(f"Installed NPC dialogue logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_native_victory_peaceful_npc_conversation", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "audio_verified": False, "passed": False}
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
        # The client owning Enrico's letter acts; the other only observes.
        states = _states(probes, time.monotonic() + timeout, guard)
        if letter_holder(states[1]) and not letter_holder(states[0]):
            probes.reverse()
            evidence["acting_client"] = "client-b"
        else:
            evidence["acting_client"] = "client-a"
        talk_to_npc(probes, guard, server, FATIMA, timeout, evidence, from_afar=True)
        give_letter(probes, guard, timeout, evidence)
        follow_npc_once(probes, guard, server, FATIMA, timeout, evidence)
        ordered = [probe.managed for probe in probes]
        probes, guard = follow_into_a10(probes, guard, server, ordered, run / "server", timeout, evidence)
        probes, guard = follow_to_hideout(probes, guard, server, ordered, timeout, evidence)
        miguel_reads_letter(probes, guard, server, timeout, evidence)
        settle_basement(probes, guard, timeout, evidence)
        basement_exit_menu(probes, guard, server, timeout, evidence)
        recruit_npc(probes, guard, server, IRA, timeout, evidence)
        probes, guard = leave_basement(probes, guard, server, ordered, timeout, evidence)
        probes, guard = militia_in_omerta(probes, guard, server, ordered, timeout, evidence)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print("PASS: a click on Fatima under stock's talk cursor opened her conversation in stock's talk panel on "
              "both replicas (only the initiator answers): Friendly advanced and Done closed it; the letter holder talked "
              "to her again, clicked Give (the panel closed and the merc's inventory opened) and gave her Enrico's "
              "letter with the item cursor, she led the squad across A9, and after a "
              "shared return, travel and peaceful entry she led it through A10 until her hideout action took the squad down "
              "into Miguel's basement through the checkpointed co-op traversal, where the basement conversations played "
              "through, Miguel read Enrico's letter, Ira joined the squad, her last panel closed and Miguel sent the squad "
              "back up to A10, it walked "
              "to A9 on the map, and every merc's militia box showed Train grey there (no facility in Omerta).",
              flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed NPC dialogue failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "npc-dialogue-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")
        if "server" in locals():
            lines = [line for line in log_text(server).splitlines() if "runtime failed" in line or "talk" in line]
            print("\n".join(lines[-20:]), flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
