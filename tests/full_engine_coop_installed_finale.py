#!/usr/bin/env python3
"""The finale of the campaign driver (--finale): Deidranna's death in her palace.

The squad stands on the map at P3 after the trip there, the palace's garrison beaten. A player enters it with stock's
Tactical button and the players bandage the wounded (stock's Alt+A). The palace's map lays 207 mines a merc walks
onto unseen, locks its doors, and closes Deidranna's rooms to the grounds: stock's movement costs join them to the
rest of the map by no tile, only by their stairs down (a player gets in over a roof or through a wall blown open,
which the test players cannot). The fixture (JA2_COOP_ENTRY_OPEN_PALACE, set by --finale) clears the mines, unlocks
the doors (kicks and picks are proven elsewhere) and sets the squad down in her rooms, some tiles from her; a player
walks a merc up to her. Deidranna is neutral as stock places her, so the co-op client offers her as
no target; a player clicks her tile with the fire cursor, which is how the client shoots at somebody it does not count
as hostile (stock's gun shoots whoever stands on the tile it is aimed at). Hit, she turns hostile, as in stock; if a
battle starts the fight player goes on with it. The server runs stock's death handling and both clients must show
the campaign won.
"""
import re
import time

from full_engine_coop_installed_auto_bandage import AUTO_BANDAGE, ENDED as BANDAGE_ENDED, ask, campaign_ui, wait_ui
from full_engine_coop_installed_camera import press
from full_engine_coop_installed_campaign_complete import COMPLETE_MARKER, wait_complete
from full_engine_coop_installed_contracts import skip_scene
from full_engine_coop_installed_exit_grid import (
    CHECKPOINT_MARKER as EXIT_CHECKPOINT, actor_of, clear_view_of, click_exit, exit_grids, tactical_counts, wait_count,
    wait_tactical,
)
from full_engine_coop_installed_fought_battle import APPLIED, Fight, answer, friend_in_the_way
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_map_time import middle
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_npc_dialogue import find_actor, fixture_npc_position, talk_tiles
from full_engine_coop_installed_own_sector import APPLIED as MAP_APPLIED, ENTER_SECTOR, press_tactical
from full_engine_coop_installed_process_smoke import SmokeFailure, log_text, wait_for_marker
from full_engine_coop_installed_loaded_attack import (
    ACCEPT_REINFORCEMENTS, BATTLE, CHECKPOINT_MARKER, MAP_RETURN_MARKER, STAGE_PREPARED, STAGE_REINFORCEMENTS,
    run_until_battle,
)
from full_engine_coop_installed_campaign import answer_reinforcements, require_applied, wait_shared, wait_ui as wait_map_ui
from full_engine_coop_installed_coordination import leader_of
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors

QUEEN = 75
BASEMENT = [3, 16, 1]       # the palace's basement, down her stairs
MAP_STALE = 4               # a campaign action on a view a revision behind
TAKE_EXIT_GRID = 13
PALACE = [3, 16]
SHOT_APPLIED, SHOT_REFUSED, SETTLING = 3, (2, 4, 5), 12
SHOTS = 60
SEARCH_SECONDS = 180        # a search for a way to her, when no tile near her can be reached


def bandage(leg, evidence, timeout=240):
    """Stock's Alt+A and Y: after the palace's battle the players bandage the wounded, who would otherwise bleed
    out during the search. A refusal (no kit left, say) is closed with stock's OK and the search goes on."""
    states = _states(leg.probes, time.monotonic() + 30, leg.guard)
    if not any(actor["team"] == 0 and actor["life"] > 0 and actor.get("bleeding", 0) > 0
               for state in states for actor in state["actors"]):
        return
    probe, deadline = leg.probes[0], time.monotonic() + timeout
    ended = len(BANDAGE_ENDED.findall(log_text(leg.server)))
    before = campaign_ui(probe, leg.guard, deadline).get("action_result")
    ask(probe, leg.guard, deadline)
    press(probe, leg.guard, deadline, "Y")
    while time.monotonic() < deadline:
        ends = BANDAGE_ENDED.findall(log_text(leg.server))
        if len(ends) > ended:
            evidence["bandage"] = ends[-1][0]
            return
        result = campaign_ui(probe, leg.guard, deadline).get("action_result")
        if result and result != before and result["action"] == AUTO_BANDAGE and result["outcome"] != MAP_APPLIED:
            box = wait_ui(probe, leg.guard, deadline, lambda value: value["box"]["shown"], "stock's refusal box")["box"]
            click(probe, leg.guard, deadline, *middle(box["button"]), "LEFT")
            evidence["bandage"] = f"refused: {box['text']}"
            return
        leg.guard()
        time.sleep(0.2)
    raise SmokeFailure("the players' auto-bandage in the palace never ended")


def scene_due(server):
    """A Meanwhile scene came due and nobody has skipped it yet: the server holds every order until then."""
    text = log_text(server)
    return text.count("[dedicated] native meanwhile pending:") > text.count("[dedicated] native meanwhile skipped:")


def queen_of(state):
    return find_actor(state, lambda actor: actor["profile"] == QUEEN)


def shooter_of(states):
    """(player, merc): a merc with a loaded gun in hand, of either player, the nearest to the queen with a clear line
    to her when she is seen. A long trip leaves some with empty hands: stock makes a hit merc drop the gun now and
    then."""
    mercs = []
    for sender, state in enumerate(states):
        assigned = {tuple(actor) for actor in state.get("assigned", [])}
        mercs += [(sender, actor) for actor in state["actors"] if (actor["slot"], actor["inc"]) in assigned and
                  actor["life"] > 0 and actor["primary"]["ammo_count"] > 0]
    if not mercs:
        raise SmokeFailure("no merc in the palace has a loaded gun in hand")
    queen = queen_of(states[0])
    if queen:
        # One with no teammate on the line to her first: stock's bullet may hit whoever stands there.
        grids = {merc["grid"] for _, merc in mercs}
        mercs.sort(key=lambda pair: (friend_in_the_way(states[0]["columns"], pair[1]["grid"], queen["grid"],
                                                       grids - {pair[1]["grid"]}),
                                     (pair[1]["world_x"] - queen["world_x"]) ** 2 +
                                     (pair[1]["world_y"] - queen["world_y"]) ** 2))
    return mercs[0]


def shoot_at(leg, sender, shooter, queen, timeout):
    """One shot at her, as a click with the fire cursor: on her once she counts as hostile (the client offers her as
    a target then), else on her tile. The server's answer."""
    probe, deadline = leg.probes[sender], time.monotonic() + timeout
    if queen.get("hostile"):
        reply = probe.receive(probe.send("FIRE", shooter["slot"], shooter["inc"], queen["slot"], queen["inc"]),
                              ("fire", "error"), deadline, leg.guard)
    else:
        reply = probe.receive(probe.send("FIRE_TILE", shooter["slot"], shooter["inc"], queen["grid"], 0),
                              ("fire_tile", "error"), deadline, leg.guard)
    if reply.get("kind") not in ("fire", "fire_tile") or not reply.get("submitted"):
        return "not sent"
    while time.monotonic() < deadline:
        receipt = _states(leg.probes, deadline, leg.guard)[sender].get("receipt") or {}
        if receipt.get("command") == reply["command"]:
            if receipt.get("status") == SHOT_APPLIED:
                return "applied"
            if receipt.get("status") in SHOT_REFUSED:
                return "settling" if receipt.get("reason") == SETTLING else f"refused {receipt.get('reason')}"
        time.sleep(0.1)
    raise SmokeFailure("the shot at the queen's tile got no answer")


def pursue(leg, sender, merc, where, timeout):
    """The players saw her run off: a player walks the merc onto a free tile near where the server has her, until
    she is seen, a battle starts or the merc stands still. The tile the walk went for, or None if none was taken."""
    identity, deadline = (merc["slot"], merc["inc"]), time.monotonic() + timeout
    state = _states(leg.probes, deadline, leg.guard)[sender]
    for target in talk_tiles(state, merc, where)[:8]:
        probe = leg.probes[sender]
        reply = probe.receive(probe.send("MOVE", *identity, target), ("move", "error"), deadline, leg.guard)
        if not reply.get("submitted") or not reply.get("command"):
            continue
        final = None
        while final is None and time.monotonic() < deadline:
            final = answer(_states(leg.probes, deadline, leg.guard)[sender], reply["command"])
            time.sleep(0.1)
        if not final or final[0] != APPLIED:
            continue
        still, place, until = time.monotonic(), None, min(deadline, time.monotonic() + 90)
        while time.monotonic() < until:
            states = _states(leg.probes, deadline, leg.guard)
            if states[0]["in_combat"] or any(queen_of(value) for value in states):
                break
            now = (find_actor(states[sender], lambda actor: (actor["slot"], actor["inc"]) == identity) or {}).get("grid")
            if now != place:
                still, place = time.monotonic(), now
            elif time.monotonic() - still > 3:
                break
            time.sleep(0.2)
        return target
    return None


def queen_below(server):
    """Whether her profile is in the palace's basement: hostile, she flees down her stairs, as in stock."""
    sectors = re.findall(r"\[co-op entry test\] queen profile sector=(\d+),(\d+),(\d+)", log_text(server))
    return bool(sectors) and [int(value) for value in sectors[-1]] == BASEMENT


def follow_down(leg, evidence, timeout):
    """She went down her stairs: a player walks the selected merc near them, clicks them (stock's exit menu) and
    takes its OK, which walks the merc on and takes the squad down after her. "taken", "no way" (no tile near the
    stairs could be reached) or "again" (a scene came due on the way)."""
    from full_engine_coop_installed_npc_dialogue import conversations
    record = {}
    evidence.setdefault("down", []).append(record)
    stairs = [source for source, _ in exit_grids(leg.server, tuple(BASEMENT))]
    if not stairs:
        raise SmokeFailure("the palace lists no stairs down")
    stairs = stairs[0]
    selected = tuple(conversations(leg.probes[:1], leg.guard, time.monotonic() + timeout)[0]["selected"])
    state = _states(leg.probes, time.monotonic() + timeout, leg.guard)[0]
    merc = actor_of(state, selected)
    if merc is None:
        raise SmokeFailure(f"client A's selected merc {selected} is not in the palace")
    record["stairs"], record["merc"] = stairs, list(selected)
    record["near"] = pursue(leg, 0, merc, {"grid": stairs, "level": 0}, timeout)
    if record["near"] is None:
        return "no way"     # not yet: the loop's search opens doors
    record["cleared"] = clear_view_of(leg.probes, leg.guard, timeout, stairs)
    counts = tactical_counts(leg.server, leg.clients)
    checkpoints = log_text(leg.server).count(EXIT_CHECKPOINT)
    down = f"[dedicated] exit-grid traversal accepted to ({BASEMENT[0]},{BASEMENT[1]},{BASEMENT[2]})"
    taken = log_text(leg.server).count(down)
    before = (campaign_ui(leg.probes[0], leg.guard, time.monotonic() + timeout).get("action_result") or {}).get(
        "request_id", 0)
    click_exit(leg.probes[0], leg.guard, time.monotonic() + timeout, stairs,
               lambda: log_text(leg.server).count(down) > taken, walk=True)
    deadline = time.monotonic() + timeout
    record["walk"] = [merc["grid"]]
    while log_text(leg.server).count(down) <= taken:
        leg.guard()
        # The merc's tiles on the way, and the server's answer to the exit once the merc stands on the stairs.
        now = actor_of(_states(leg.probes[:1], deadline, leg.guard)[0], selected)
        if now is not None and now["grid"] != record["walk"][-1]:
            record["walk"].append(now["grid"])
        result = campaign_ui(leg.probes[0], leg.guard, deadline).get("action_result") or {}
        if result.get("request_id", 0) > before and result.get("action") == TAKE_EXIT_GRID and \
                result.get("outcome") != MAP_APPLIED:
            raise SmokeFailure(f"the server refused the stairs down: {result}; the merc walked {record['walk']}")
        if scene_due(leg.server):
            record["scene"] = True
            return "again"      # a scene holds every order: the loop skips it, and the stairs are taken again
        if time.monotonic() > deadline:
            raise SmokeFailure("the server never took the squad down the palace's stairs")
        time.sleep(0.1)
    record["accepted"] = [line for line in log_text(leg.server).splitlines() if line.startswith(down)][-1]
    wait_count(leg.server, EXIT_CHECKPOINT, checkpoints + 1, timeout)
    wait_tactical(leg.server, leg.clients, counts, timeout)
    leg.planned += 1
    leg.readmit()
    print(f"Finale: after her down the stairs ({record['accepted']}).", flush=True)
    return "taken"


def army_battle(leg, evidence):
    """An army reached the palace while the squad stood there in peace: the server took everyone to the map
    (walls 3/3n). The leader runs time until the battle is asked, YES to militia next door if stock asks, any
    player goes to the sector, and the players fight it out; then the finale goes on in the palace."""
    record = {}
    evidence.setdefault("armies", []).append(record)
    leg.planned += 1
    leg.readmit()
    asking = run_until_battle(leg.probes, leg.guard, leg.timeout, leg.evidence)
    leg.checkpoints = log_text(leg.server).count(CHECKPOINT_MARKER)
    arrival = asking["campaign"][0]["arrival"]
    record["asked"] = {key: arrival.get(key) for key in ("kind", "x", "y", "z", "stage")}
    if arrival["kind"] != BATTLE or [arrival["x"], arrival["y"]] != PALACE:
        raise SmokeFailure(f"an arrival the finale does not take: {arrival}")
    follower = 1 - leader_of(leg.probes, leg.guard, leg.timeout)
    decision = arrival["decision"]
    if arrival["stage"] == STAGE_REINFORCEMENTS:
        deadline = time.monotonic() + leg.timeout
        ui = wait_map_ui(leg.probes[follower], deadline, leg.guard,
                         lambda value: value["ready"] and value["enabled"] and value["decision"] == decision)
        before = (ui["action_result"] or {}).get("request_id", 0)
        clicked = answer_reinforcements(leg.probes[follower], ui, True, deadline, leg.guard)
        answered = wait_map_ui(leg.probes[follower], deadline, leg.guard,
                               lambda value: not value["action_pending"] and value["action_result"] is not None and
                               value["action_result"]["request_id"] > before)
        require_applied(answered["action_result"], clicked["ui"], ACCEPT_REINFORCEMENTS, decision=decision)
        record["militia_called"] = True
    prepared = wait_shared(leg.probes, leg.guard, leg.timeout,
                           lambda value: value["campaign"][0]["arrival"]["decision"] == decision and
                           value["campaign"][0]["arrival"]["stage"] == STAGE_PREPARED, asking)
    previous = max(_secured_marker_sectors(leg.server), default=0)
    leg.enter_battle(prepared["campaign"][0]["arrival"], follower)
    fight = Fight(leg.probes, leg.guard, leg.server, leg.battle_seconds, record.setdefault("fight", {}))
    fight.won = lambda: COMPLETE_MARKER in log_text(leg.server) or \
        max(_secured_marker_sectors(leg.server), default=0) > previous
    fight.run()
    leg.probes = [_Probe(client) for client in leg.clients]
    if record["fight"].get("outcome") != "won":
        raise SmokeFailure(f"the battle for the palace ended {record['fight'].get('outcome') or 'without an end'}: {record}")
    print(f"Finale: an army came for the palace; won by fighting in {record['fight']['turns']} turns.", flush=True)


def finale(leg, timeout, evidence):
    # 1. Into the palace from the map.
    counts = tactical_counts(leg.server, leg.clients)
    answer = press_tactical(leg, 0)
    for _ in range(5):
        if (answer["action"], answer["outcome"]) != (ENTER_SECTOR, MAP_STALE):
            break
        time.sleep(0.5)     # pressed on a view a revision behind, as the map came back: pressed again
        answer = press_tactical(leg, 0)
    if (answer["action"], answer["outcome"]) != (ENTER_SECTOR, MAP_APPLIED):
        raise SmokeFailure(f"the palace could not be entered from the map: {answer}")
    wait_for_marker(leg.server, f"[dedicated] peaceful sector entered ({PALACE[0]},{PALACE[1]},0)", timeout)
    wait_tactical(leg.server, leg.clients, counts, timeout)
    leg.readmit()
    opened = re.findall(r"\[co-op entry test\] palace opened: mines cleared=(\d+) doors unlocked=(\d+)",
                        log_text(leg.server))
    evidence["palace_opened"] = [[int(mines), int(doors)] for mines, doors in opened]   # JA2_COOP_ENTRY_OPEN_PALACE
    wait_for_marker(leg.server, "[co-op entry test] palace entered:", timeout)
    evidence["palace_entered"] = re.findall(r"\[co-op entry test\] palace (?:squad|entered): ([^\n]*)", log_text(leg.server))
    if not re.search(r"moved=[1-9]", "\n".join(evidence["palace_entered"])):
        raise SmokeFailure(f"the fixture set nobody down in Deidranna's rooms: {evidence['palace_entered']}")
    print(f"Finale: in the palace (the fixture cleared and unlocked: {evidence['palace_opened']}; "
          f"{evidence['palace_entered'][-1]}).", flush=True)

    # 2. Up to her, then shots at her tile until she is dead; a battle is fought out.
    evidence["walks"], evidence["shots"] = [], []
    returns = [log_text(leg.server).count(MAP_RETURN_MARKER)]
    returning = lambda: log_text(leg.server).count(MAP_RETURN_MARKER) > returns[0]
    for _ in range(SHOTS):
        if returning():
            returns[0] = log_text(leg.server).count(MAP_RETURN_MARKER)
            army_battle(leg, evidence)
            continue
        states = _states(leg.probes, time.monotonic() + timeout, leg.guard)
        state = states[0]
        queen = queen_of(state)
        if queen and queen["life"] <= 0 or COMPLETE_MARKER in log_text(leg.server):
            break
        if scene_due(leg.server):
            # The campaign's clock runs in the palace too; its scenes are skipped as anywhere.
            if skip_scene(leg.probes, leg.guard, 60, evidence):
                evidence["scenes"] = evidence.get("scenes", 0) + 1
            else:
                time.sleep(0.5)
            continue
        if state["in_combat"]:
            # Hostile, she flees (unarmed) through the palace's doors; the fight player fights her battle (it
            # searches for her, opening doors, while nobody sees her) until it ends or she is dead.
            record = {}     # one per round: a scene or the map can break a round off
            evidence.setdefault("fights", []).append(record)
            fight = Fight(leg.probes, leg.guard, leg.server, leg.battle_seconds, record)
            # A scene that comes due holds every order: the fight stops for it, the loop skips it, the fight goes on.
            fight.won = lambda: COMPLETE_MARKER in log_text(leg.server) or scene_due(leg.server) or returning() or \
                not _states(leg.probes, time.monotonic() + timeout, leg.guard)[0]["in_combat"]
            # While nobody sees anyone the fight player walks to where an enemy was last seen: to begin with, to her.
            if (where := fixture_npc_position(leg.server, QUEEN)) is not None and where["level"] == 0:
                fight.last_seen = where["grid"], state["turn_serial"]
            fight.run()
            leg.probes = [_Probe(client) for client in leg.clients]
            if record.get("outcome") != "won":
                raise SmokeFailure(f"the queen's battle ended {record.get('outcome') or 'without an end'}: {record}")
            continue
        if not queen and "bandage" not in evidence:
            # Out of her sight the players first bandage whoever bleeds from the palace's battle.
            evidence["bandage"] = None
            bandage(leg, evidence)
            continue
        sender, shooter = shooter_of(states)
        if not queen and queen_below(leg.server) and not any(down.get("accepted") for down in evidence.get("down", ())):
            # She went down her stairs: the squad follows; with no way to them yet, the fight player searches.
            down = follow_down(leg, evidence, timeout)
            if down == "again":
                continue
            target = "stairs" if down == "taken" else None
        elif not queen:
            # Nobody sees her: she has run off (unarmed and hostile, she flees). A player walks a merc after her,
            # to where the server has her; if no tile near her can be reached, the fight player searches a while,
            # opening the doors on the way.
            where = fixture_npc_position(leg.server, QUEEN)
            if where is None:
                raise SmokeFailure("Deidranna is not in the palace")
            target = pursue(leg, sender, shooter, where, timeout)
            evidence["walks"].append({"her": where["grid"], "to": target})
        if not queen:
            if target is None:
                record = {}
                evidence.setdefault("searches", []).append(record)
                search = Fight(leg.probes, leg.guard, leg.server, SEARCH_SECONDS, record)
                search.won = lambda: COMPLETE_MARKER in log_text(leg.server) or scene_due(leg.server) or \
                    returning() or any(queen_of(value) for value in _states(leg.probes, time.monotonic() + timeout,
                                                                             leg.guard))
                try:
                    search.run()
                except SmokeFailure as error:
                    if "did not end in time" not in str(error):
                        raise
                    record["outcome"] = "time up"     # the doors it opened stay open: the next walk may get there
                leg.probes = [_Probe(client) for client in leg.clients]
            continue
        result = shoot_at(leg, sender, shooter, queen, timeout)
        evidence["shots"].append({"player": sender, "shooter": [shooter["slot"], shooter["inc"]], "grid": queen["grid"],
                                  "life": queen["life"], "hostile": queen.get("hostile"), "result": result})
        if result == "settling":
            time.sleep(1.0)
        elif result != "applied":
            evidence["walks"].append({"her": queen["grid"], "to": pursue(leg, sender, shooter, queen, timeout)})
        time.sleep(0.5)
    else:
        raise SmokeFailure(f"Deidranna still lives after {SHOTS} tries: {evidence['shots'][-3:]}")

    # 3. Stock's death handling on the server; the campaign is won on both clients.
    wait_for_marker(leg.server, COMPLETE_MARKER, timeout)
    evidence["complete"] = [value.get("campaign_complete") for value in wait_complete(leg.probes, leg.guard, timeout)]
    print(f"Finale: Deidranna is dead after {len(evidence['shots'])} shot(s); both players see the campaign won.",
          flush=True)
