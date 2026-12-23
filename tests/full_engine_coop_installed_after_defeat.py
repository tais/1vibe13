#!/usr/bin/env python3
"""Installed: the whole squad dies in the first battle, and the campaign goes on.

Two clients lose the starter battle (the test host wipes the squad out; stock
ends the battle and takes the sector away). A player answers the defeat box. The
time leader tries to run the clock, and stock's box tells that player, and only
that one, to hire new mercs first. The other player hires new mercs through the laptop, and the time leader runs the
clock to their landing. The army holds Omerta and nobody is left elsewhere, so
there is no free sector to land in: stock then drops the new squad into the
landing sector, enemies or not. Required: every hired merc lands in A9, both
players get the battle's panel there once everybody of that flight has landed,
the new squad is in the sector when a player enters it, the battle is won
(seeded), and the server stops with a clean checkpoint. --answer retreat: the
player clicks Retreat instead, and the squad walks out of A9. Queued Screen
input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_battle_notice import KEY_ENTER, LOSS_TEXT, observe_loss, send_key, wait_box
from full_engine_coop_installed_campaign import map_key, paired_query, query
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_contracts import press_run
from full_engine_coop_installed_decision_resume import answer
from full_engine_coop_installed_defensive_entry import ASSIGNMENT_DEAD
from full_engine_coop_installed_drassen_leg import BATTLE_DECISION, CHECKPOINT_MARKER, Leg
from full_engine_coop_installed_exit_grid import seed_victory, wait_count
from full_engine_coop_installed_hiring import (
    AIM_ESC, aim_input, select_offer, validate_receipt, wait_aim, wait_snapshot,
)
from full_engine_coop_installed_map_time import middle
from full_engine_coop_installed_movement import MovementFailure, _states
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_time_lead import map_reply, no_time_box, time_box

ROOT = Path(__file__).resolve().parents[1]
STRATEGIC, PREPARED, A9 = 2, 2, [9, 1, 0]
DEFEATED = 1                            # the battle notice's kind
NO_USABLE_MERCS = 7                     # CoopCampaignTimeOutcome
HIRE_FIRST_TEXT = "You can't compress time until you hire some new mercs!"    # stock's pMapErrorString[39]
SEVEN_DAYS, ENTER, DAYS = 5, 7, 7       # AIM_INPUT's keys for a week and Enter; the contract


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--hires", type=int, default=3, help="how many mercs the player hires")
    parser.add_argument("--answer", choices=("enter", "retreat"), default="enter")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900 or not 1 <= args.hires <= 6:
        parser.error("1..900 seconds, 1..6 hires")
    return args


def week_price(quote):
    """What the laptop asks for a week: with the merc's equipment when there is any to buy, as in stock."""
    return quote["total"][3 if quote["gear_available"] and quote["gear_cost"] else 2]


def cheapest(quotes, balance):
    """The cheapest merc on offer whom the balance can pay for a week (None without one). Asked again before every
    hire: each new colleague can make another merc refuse."""
    offers = sorted((week_price(quote), quote["profile"]) for quote in quotes if quote["status"] == 1)
    return offers[0][1] if offers and offers[0][0] <= balance else None


def hire_squad(leg, player, wanted, steps):
    """The player hires `wanted` mercs for a week, the cheapest on offer each time. Returns the receipts."""
    receipts = []
    while len(receipts) < wanted:
        offers = wait_snapshot(leg.probes, leg.guard, leg.timeout, lambda s: s["quotes"][0]["available"] and
                               s["quotes"][0]["economy_revision"] == s["economy"][0]["revision"], leg.evidence)
        profile = cheapest(offers["quotes"][0]["quotes"], offers["economy"][0]["balance"])
        if profile is None:
            raise SmokeFailure(f"nobody else can be hired after {len(receipts)} of {wanted} mercs")
        receipts.append(hire(leg, player, profile, steps))
        quote = next(quote for quote in offers["quotes"][0]["quotes"] if quote["profile"] == profile)
        if receipts[-1]["buy_gear"] != bool(quote["gear_available"] and quote["gear_cost"]):
            raise SmokeFailure(f"the laptop did not offer profile {profile} with their equipment: {receipts[-1]}")
    return receipts


def unarmed(actors, receipts):
    """The mercs hired with their equipment who hold nothing."""
    hands = {(actor["slot"], actor["inc"]): actor["primary"]["item"] for actor in actors if actor["team"] == 0}
    return [receipt["actor"] for receipt in receipts if receipt["buy_gear"] and not hands.get(tuple(receipt["actor"]))]


def hire(leg, index, profile, steps):
    """Player `index` hires this merc for a week: pick the row, a week, Enter and Enter again. Returns the receipt."""
    probe, deadline = leg.probes[index], time.monotonic() + leg.timeout
    ui = select_offer(probe, profile, deadline, leg.guard, steps)
    if ui["days"] != DAYS:
        steps.append(aim_input(probe, ui, SEVEN_DAYS, deadline, leg.guard))
    ui = wait_aim(probe, deadline, leg.guard, lambda v: v["ready"] and v["enabled"] and v["can_hire"] and
                  not v["armed"] and v["profile"] == profile and v["days"] == DAYS)
    earlier = (ui["hire_result"] or {}).get("request_id", 0)
    steps.append(aim_input(probe, ui, ENTER, deadline, leg.guard))
    armed = wait_aim(probe, deadline, leg.guard, lambda v: v["ready"] and v["armed"])
    steps.append(aim_input(probe, armed, ENTER, deadline, leg.guard))
    done = wait_aim(probe, deadline, leg.guard, lambda v: not v["hire_pending"] and v["hire_result"] is not None and
                    v["hire_result"]["request_id"] > earlier)["hire_result"]
    if not validate_receipt(done) or done["outcome"] != 1:
        raise SmokeFailure(f"the hire of profile {profile} was not applied: {done}")
    return done


def close_laptop(leg, index, steps):
    probe, deadline = leg.probes[index], time.monotonic() + leg.timeout
    ui = wait_aim(probe, deadline, leg.guard, lambda v: v["ready"] and v["enabled"])
    while ui["open"]:
        steps.append(aim_input(probe, ui, AIM_ESC, deadline, leg.guard))
        ui = wait_aim(probe, deadline, leg.guard, lambda v, before=ui: v["ready"] and v["enabled"] and
                      (not v["open"] or v["armed"] != before["armed"]))


def landed(economy, actors):
    """Those of the hired mercs who are on the ground, as the roster shows them."""
    return [row for row in economy["roster"] if row["actor"] in actors and not row["pending_hire"]]


def landing_problem(rows, actors, decision):
    """What is wrong with the landing once the server asks for the battle (empty when it holds)."""
    if [decision["x"], decision["y"], decision["z"]] != A9 or decision["kind"] != BATTLE_DECISION:
        return f"the decision after the landing is not the battle for A9: {decision}"
    if len(rows) != len(actors):
        return f"the battle's panel came with {len(rows)} of {len(actors)} hired mercs on the ground"
    elsewhere = [row for row in rows if row["sector"] != A9 or row["group"] == [0, 0] or row["between"]]
    if elsewhere:
        return f"a hired merc is not in a squad in A9: {elsewhere}"
    if decision["involved"] != len(actors):
        return f"the panel counts {decision['involved']} of our mercs, not {len(actors)}"
    return ""


def run_to_the_landing(leg, actors):
    """The leader runs the clock until the server asks for a decision; returns it with the landed mercs' rows."""
    deadline, last_time = time.monotonic() + leg.timeout, 0
    while time.monotonic() < deadline:
        snapshot = wait_snapshot(leg.probes, leg.guard, leg.timeout, lambda s: s["campaign"][0]["phase"] == STRATEGIC,
                                 leg.evidence)
        campaign = snapshot["campaign"][0]
        if campaign["arrival"]["decision"]:
            return campaign["arrival"], landed(snapshot["economy"][0], actors), campaign["world_seconds"]
        leader = next(index for index, value in enumerate(snapshot["campaign"]) if value["local_leader"])
        if not campaign["compression_active"]:
            last_time = press_run(leg.probes[leader], leg.guard, last_time, leg.evidence)
        time.sleep(0.5)
    raise SmokeFailure("no decision came within the time: the new squad never met the army")


def answer_defeat(leg, sector=(9, 1, 0)):
    """Both clients show stock's defeat box; one player answers OK. The map return that follows reconnects both clients
    at once, so the server's next checkpoint is the answer."""
    deadline, notice = time.monotonic() + leg.timeout, leg.evidence.setdefault("notice", {"inputs": []})
    while True:
        views = notice["views"] = observe_loss(leg.probes, leg.guard, deadline, leg.evidence, outcome=DEFEATED,
                                                   sector=sector)
        try:
            notice["box"] = wait_box(leg.probes[1], views[1], LOSS_TEXT[DEFEATED], deadline, leg.guard)["box"]
            break
        except MovementFailure:     # the last death still moved a revision: read the notice again
            if time.monotonic() > deadline:
                raise
    send_key(leg.probes[1], views[1], KEY_ENTER, deadline, leg.guard, notice)


def refusal_problem(before, after):
    """What is wrong with the refused time setting `after`, the leader's answer (`before`: the one before it)."""
    answer = after.get("time_result")
    if not answer or answer["request_id"] <= (before.get("time_result") or {}).get("request_id", 0):
        return "the server never answered the time setting"
    return "" if answer["outcome"] == NO_USABLE_MERCS else f"the server's answer does not say why: {answer}"


def time_waits_for_a_squad(leg):
    """The leader presses Space with nobody left alive: stock's OK box says to hire first, and time stays stopped."""
    deadline = time.monotonic() + leg.timeout
    campaigns = paired_query(leg.probes, "CAMPAIGN", "campaign", deadline, leg.guard)
    leader = next(index for index, value in enumerate(campaigns) if value["local_leader"])
    probe = leg.probes[leader]
    map_reply(probe, leg.guard, deadline, lambda value: value["shown"] and value["panel"]["frames"] > 0, "the map's panel")
    before = query(probe, "CAMPAIGN_UI", "campaign_ui", deadline, leg.guard)
    map_key(probe, leg.guard, deadline, "SPACE")
    box = time_box(probe, leg.guard, deadline, HIRE_FIRST_TEXT, 1)
    problem = refusal_problem(before, query(probe, "CAMPAIGN_UI", "campaign_ui", deadline, leg.guard))
    if problem:
        raise SmokeFailure(problem)
    other = map_reply(leg.probes[1 - leader], leg.guard, deadline, lambda value: value["shown"], "the other player's map")
    if other["assign"]["message_shown"]:
        raise SmokeFailure(f"the other player got a box too: {other['assign']['text']!r}")
    click(probe, leg.guard, deadline, *middle(box["button"]), "LEFT")
    no_time_box(probe, leg.guard, deadline)
    after = paired_query(leg.probes, "CAMPAIGN", "campaign", deadline, leg.guard)
    if any(value["world_seconds"] != campaigns[0]["world_seconds"] or value["compression_active"] for value in after):
        raise SmokeFailure(f"time ran without a squad: {after}")
    leg.evidence["time_refused"] = {"leader": leader, "text": box["text"]}


def lose_and_come_back(leg, hires, choice):
    """The defeat, the hires, the landing and the second battle for A9."""
    evidence = leg.evidence
    leg.sequence += 1
    evidence["defeat"] = seed_victory(leg.run / "server", leg.settled(), leg.sequence, "starter-defeat")
    answer_defeat(leg)
    leg.checkpoints += 1
    leg.planned += 1
    wait_count(leg.server, CHECKPOINT_MARKER, leg.checkpoints, leg.timeout)
    leg.readmit()
    before = wait_snapshot(leg.probes, leg.guard, leg.timeout, lambda s: s["campaign"][0]["phase"] == STRATEGIC and
                           s["economy"][0]["available"] and s["quotes"][0]["available"], evidence)
    evidence["after_defeat"] = before["economy"][0]
    alive = [row for row in before["economy"][0]["roster"] if row["assignment"] != ASSIGNMENT_DEAD]
    if alive:
        raise SmokeFailure(f"somebody survived the seeded defeat: {alive}")
    time_waits_for_a_squad(leg)
    quotes = before["quotes"][0]
    evidence["landing"] = {"sector": quotes["landing"], "minute": quotes["arrival_minutes"]}
    player, steps = 1, evidence.setdefault("laptop", [])
    receipts = evidence["hires"] = hire_squad(leg, player, hires, steps)
    close_laptop(leg, player, steps)
    actors = [receipt["actor"] for receipt in receipts]
    print(f"The squad is dead; a player hired {len(actors)} new mercs, due in "
          f"{quotes['landing']} at minute {quotes['arrival_minutes']}.", flush=True)
    decision, rows, seconds = run_to_the_landing(leg, actors)
    evidence["decision"], evidence["landed"], evidence["landed_world_seconds"] = decision, rows, seconds
    problem = landing_problem(rows, actors, decision)
    if problem:
        raise SmokeFailure(problem)
    if seconds < quotes["arrival_minutes"] * 60:
        raise SmokeFailure(f"the battle came at {seconds} s, before the flight of minute {quotes['arrival_minutes']}")
    if choice == "retreat":
        snapshot = wait_snapshot(leg.probes, leg.guard, leg.timeout, lambda s: s["campaign"][0]["arrival"]["stage"] == PREPARED,
                                 evidence)
        evidence["retreat"] = answer(leg, snapshot, choice)
        return
    campaigns = paired_query(leg.probes, "CAMPAIGN", "campaign", time.monotonic() + leg.timeout, leg.guard)
    leader = next(index for index, value in enumerate(campaigns) if value["local_leader"])
    leg.enter_battle(decision, 1 - leader)
    states = _states(leg.probes, time.monotonic() + leg.timeout, leg.guard)
    ours = [[actor["slot"], actor["inc"]] for actor in states[0]["actors"] if actor["team"] == 0 and actor["life"] > 0]
    owned = [merc for state in states for merc in state["assigned"]]
    evidence["second_battle"] = {"mercs": ours, "owned": owned, "unarmed": unarmed(states[0]["actors"], receipts)}
    if evidence["second_battle"]["unarmed"]:
        raise SmokeFailure(f"hired mercs came without the weapons that were paid for: {evidence['second_battle']}")
    if sorted(ours) != sorted(actors) or sorted(owned) != sorted(actors):
        raise SmokeFailure(f"the new squad is not the one in the battle, with a player for everybody: {ours} {owned} {actors}")
    evidence["won"] = leg.win_here()


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the defeat probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-after-defeat-"))
    print(f"Installed after-defeat logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "seeded_defeat_then_new_squad", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}",
                        args.timeout_seconds)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], args.timeout_seconds)
        leg = Leg(server, clients, run, args.timeout_seconds, evidence)
        lose_and_come_back(leg, args.hires, args.answer)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["passed"] = True
        print(f"PASS: the whole squad died in A9; stock's box told the time leader to hire first; {len(evidence['hires'])} new mercs landed there among the enemy, "
              f"both players got the battle's panel, the new squad "
              f"{'won A9 back' if args.answer == 'enter' else 'retreated from A9'}, and the server stopped with a clean "
              f"checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed after-defeat probe failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "after-defeat-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
