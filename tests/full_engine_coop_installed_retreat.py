#!/usr/bin/env python3
"""Installed retreat: a squad walks out of a battle over the map's edge.

Two clients enter the starter battle in A9, whose enemies live. The test host puts
the mercs near A9's east edge; from there everything goes through the shipping
client: the view at its scroll limit, stock's exit arrow on the screen's edge, its
click, stock's "Exiting Sector" menu and the menu's OK.

--mode all: the whole squad stands there, before anybody took turns. Cancel first
closes the menu and nothing is sent. The OK takes all four out: both players are
back on the map, the squad is on the road to A10, and A9 stays the enemy's with
every enemy in it. Then the time leader runs the clock and the squad arrives.

--mode split: in the players' turn, two of the squad stand at the edge with a third
who lies unconscious; the fourth, in a squad of their own, stands elsewhere. The
menu does not promise the map. The OK takes out the two who can walk; the battle goes
on for the others, on both screens. A seeded victory then secures A9, the players
return to the map, and the squad that left is on its way or there.

--mode fallen: three of the squad walk out in the players' turn and leave only an
unconscious one behind. Stock's lost battle follows: both players get its notice, one
answers it, and on the map A9 is the enemy's and the three are on the road to A10.

Queued mouse input, not physical OS input or painted pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_battle_notice import KEY_ENTER, LOSS_TEXT, observe_loss, send_key, wait_box
from full_engine_coop_installed_campaign import apply_time, paired_query, qualification_guard, wait_shared
from full_engine_coop_installed_cursor import EXIT_EAST, click, cursor_reply, mouse_at, wait_cursor
from full_engine_coop_installed_exit_grid import CHECKPOINT_MARKER, actor_of, seed_victory, wait_count
from full_engine_coop_installed_map_edge import EDGES, scroll_to_limit
from full_engine_coop_installed_movement import MovementFailure, _Probe, _states
from full_engine_coop_installed_peaceful_sector import (
    EXIT_MENU_LABELS, GO_TO_MAP, UI_KEYS, _secured_marker_sectors, press_exit_button, return_from_secured_sector,
)
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
SEEDED = re.compile(r"\[co-op entry test\] retreat seeded: mode=(\w+); enemies=(\d+); combat=(\d); turns=(\d); squad=(\d+)(.*)")
MERC = re.compile(r"; (\d+):(\d+) grid=(\d+) life=(\d+) squad=(\d+)")
REPORT = re.compile(r"\[co-op entry test\] retreat (under way|over): loaded=(\d); enemies=(\d+); held=(\d); between=(\d); "
                    r"retreated=(\d+); minute=(\d+)")
ACCEPTED = re.compile(r"\[dedicated\] retreat accepted to \((\d+),(\d+)\) across edge (\d+), (\d+) minute\(s\), (\d+) mercs, (\d+) down")
LEFT = re.compile(r"\[dedicated\] retreat to \((\d+),(\d+)\): result=(\d+); mercs=(\d+); stay standing=(\d+) down=(\d+) militia=(\d+)")
ABANDONED = "[dedicated] retreat abandoned: "
EAST, PLANNED, CONSCIOUS = 2, 1, 15
DEFEATED = 1            # the battle notice's outcome
# What each mode takes out and leaves behind: mercs who leave, others standing, others down.
SHARES = {"all": (4, 0, 0), "split": (2, 1, 1), "fallen": (3, 0, 1)}
DESTINATION = (10, 1)


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--mode", choices=tuple(SHARES), default="all")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def parse_seeded(text):
    """The host's line about where it put the mercs, or None."""
    found = SEEDED.search(text)
    if not found:
        return None
    return {"mode": found.group(1), "enemies": int(found.group(2)), "combat": found.group(3) == "1",
            "turns": found.group(4) == "1", "squad": int(found.group(5)),
            "mercs": [{"id": (int(m.group(1)), int(m.group(2))), "grid": int(m.group(3)), "life": int(m.group(4)),
                       "squad": int(m.group(5))} for m in MERC.finditer(found.group(6))],
            "minute": int(found.group(6).rpartition("; minute=")[2])}


def parse_report(text, what):
    for match in REPORT.finditer(text):
        if match.group(1) == what:
            loaded, enemies, held, between, retreated, minute = (int(value) for value in match.groups()[1:])
            return {"loaded": loaded == 1, "enemies": enemies, "held": held == 1, "between": between == 1,
                    "retreated": retreated, "minute": minute}
    return None


def parse_numbers(pattern, text):
    """Every number of each line the server wrote about it, oldest first."""
    return [tuple(int(value) for value in match.groups()) for match in pattern.finditer(text)]


def menu_options(everybody):
    """The exit menu's options (word, on, enabled): "Go to Map" is ticked only when nobody of the players who stands stays."""
    return [["Selected Merc", False, True], ["All Mercs in Squad", True, True], [GO_TO_MAP, everybody, False]]


def retreat_ui(probe, deadline, guard):
    answer = probe.receive(probe.send("RETREAT_UI"), "retreat_ui", deadline, guard)
    wanted = UI_KEYS | {"battle"} if answer.get("ready") is True else {"request", "kind", "ready"}
    if set(answer) != wanted:
        raise SmokeFailure(f"the retreat's Screen observation has an unexpected shape: {sorted(answer)}")
    return answer


def wait_for(guard, deadline, what, look):
    while time.monotonic() < deadline:
        found = look()
        if found:
            return found
        guard()
        time.sleep(0.1)
    raise SmokeFailure(f"{what} never came")


def open_menu(probe, guard, deadline, point, taken, everybody):
    """Stock's exit arrow on the screen's edge; its click opens the menu and sends nothing."""
    mouse_at(probe, guard, deadline, *point)
    wait_cursor(probe, guard, deadline, EXIT_EAST, within=20)
    click(probe, guard, deadline, *point, "LEFT")

    def shown():
        ui = retreat_ui(probe, deadline, guard)
        return ui if ui["ready"] and ui["menu"]["shown"] and ui["edge_armed"] else None
    ui = wait_for(guard, min(deadline, time.monotonic() + 15), "stock's exit menu", shown)
    menu = ui["menu"]
    if (ui["edge"] != list(DESTINATION) or ui["exit_tile"] != -1 or not ui["battle"] or ui["box"]["shown"] or
            menu["labels"] != EXIT_MENU_LABELS or menu["options"] != menu_options(everybody)):
        raise SmokeFailure(f"the menu is not stock's for leaving over the east edge: {ui}")
    time.sleep(1.5)
    if taken():
        raise SmokeFailure("the click alone left the battle")
    return ui


def leave(probe, guard, server, deadline, everybody, evidence):
    """On client A, whose merc is selected at the edge: Cancel once, then OK."""
    evidence["limit"] = list(scroll_to_limit(probe, guard, deadline, "RIGHT"))
    point = EDGES["east"][1](*cursor_reply(probe, guard, deadline)["screen"])
    taken = lambda: ACCEPTED.search(log_text(server))
    ui = open_menu(probe, guard, deadline, point, taken, everybody)
    evidence["menu"] = ui["menu"]
    shot = probe.receive(probe.send("SCREENSHOT"), ("screenshot", "error"), deadline, guard)
    if shot.get("kind") != "screenshot":
        raise SmokeFailure(f"the client refused SCREENSHOT: {shot}")
    time.sleep(1)
    press_exit_button(probe, guard, deadline, ui, "cancel")

    def closed():
        now = retreat_ui(probe, deadline, guard)
        return now["ready"] and not now["menu"]["shown"] and not now["edge_armed"]
    wait_for(guard, min(deadline, time.monotonic() + 15), "the end of the cancelled menu", closed)
    time.sleep(1)
    if taken():
        raise SmokeFailure("Cancel left the battle")
    press_exit_button(probe, guard, deadline, open_menu(probe, guard, deadline, point, taken, everybody), "ok")
    wait_for(guard, deadline, "the server's answer to OK", taken)


def answer_defeat(probes, guard, deadline, evidence):
    """Stock's defeat box on both screens; client B, whose merc walked out, answers OK. The return to the map cuts the
    connection at once, so the server's next checkpoint is the answer."""
    notice = evidence["notice"] = {"inputs": []}
    while True:
        views = notice["views"] = observe_loss(probes, guard, deadline, evidence, outcome=DEFEATED)
        try:
            notice["box"] = wait_box(probes[1], views[1], LOSS_TEXT[DEFEATED], deadline, guard)["box"]
            break
        except MovementFailure:     # a revision moved in between: read the notice again
            if time.monotonic() > deadline:
                raise
    send_key(probes[1], views[1], KEY_ENTER, deadline, guard, notice)


def on_the_road(group):
    return group["between"] and (group["x"], group["y"], group["next_x"], group["next_y"]) == (9, 1, *DESTINATION)


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the retreat probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix=f"ja2-coop-retreat-{args.mode}-"))
    print(f"Installed retreat ({args.mode}) logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    leaving, standing, down = SHARES[args.mode]
    nobody_stays = standing + down == 0
    evidence = {"qualification_scope": f"battle_retreat_{args.mode}", "seeded_native_fixture": True,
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
        deadline = time.monotonic() + timeout

        # 1. The host puts them at the edge; client A selects its merc there.
        states = _states(probes, deadline, guard)
        own = [[tuple(merc) for merc in state["assigned"]] for state in states]
        if [len(mercs) for mercs in own] != [2, 2]:
            raise SmokeFailure(f"the players do not have two mercs each: {own}")
        order = [own[0][0], own[1][0], own[0][1], own[1][1]]
        request = run / "server" / "retreat-trigger.request"
        request.write_text(args.mode + "".join(f" {slot} {inc}" for slot, inc in order) + "\n", encoding="ascii")
        request.rename(run / "server" / "retreat-trigger.txt")
        seeded = wait_for(guard, deadline, "the seeded retreat", lambda: parse_seeded(log_text(server)))
        evidence["seeded"] = seeded
        if [merc["id"] for merc in seeded["mercs"]] != order or not seeded["enemies"]:
            raise SmokeFailure(f"the host seeded something else: {seeded}")

        def both_see_it():
            now = _states(probes, deadline, guard)
            seen = [[actor_of(state, merc) for merc in order] for state in now]
            return all(state["ready"] and all(actors) and
                       [actor["grid"] for actor in actors] == [merc["grid"] for merc in seeded["mercs"]] and
                       (not down or (actors[2]["life"] < CONSCIOUS and state["turn_based"] and state["team"] == 0))
                       for state, actors in zip(now, seen))
        wait_for(guard, min(deadline, time.monotonic() + 60), "the mercs' new places on both screens", both_see_it)
        for _ in range(4):
            if tuple(cursor_reply(probes[0], guard, deadline)["selected"]) == order[0]:
                break
            probes[0].receive(probes[0].send("SELECT_NEXT_INPUT"), ("select_next_input", "error"), deadline, guard)
            time.sleep(1)
        else:
            raise SmokeFailure("client A could not select its merc at the edge")

        # 2. Stock's exit arrow, menu, Cancel, and then OK.
        leave(probes[0], guard, server, deadline, not standing, evidence)
        accepted = parse_numbers(ACCEPTED, log_text(server))
        if len(accepted) != 1 or accepted[0][:3] != (*DESTINATION, EAST) or accepted[0][4:] != (leaving, down):
            raise SmokeFailure(f"the server accepted something else: {accepted}")

        def done():
            if ABANDONED in log_text(server):
                raise SmokeFailure("the server gave the retreat up")
            return parse_numbers(LEFT, log_text(server))
        left = wait_for(guard, deadline, "the retreat", done)
        evidence["accepted"], evidence["left"] = accepted[0], left[0]
        if left != [(*DESTINATION, PLANNED, leaving, standing, down, 0)]:
            raise SmokeFailure(f"the squad did not leave as ordered: {left}")
        under_way = wait_for(guard, deadline, "the squad's way out", lambda: parse_report(log_text(server), "under way"))
        evidence["under_way"] = under_way
        if not under_way["between"] or under_way["retreated"] != 1 or under_way["enemies"] != seeded["enemies"]:
            raise SmokeFailure(f"the squad is not on its way out of the enemies' sector: {under_way}")

        if not standing:
            # 3a. Nobody is left who can fight: the map, for both; the enemies keep A9.
            if down:
                answer_defeat(probes, guard, deadline, evidence)
            guard = qualification_guard(server, clients, planned_reconnects=1)
            wait_count(server, CHECKPOINT_MARKER, 1, timeout)
            over = wait_for(guard, deadline, "the end of the battle", lambda: parse_report(log_text(server), "over"))
            evidence["over"] = over
            if over["enemies"] != seeded["enemies"] or not over["held"] or _secured_marker_sectors(server):
                raise SmokeFailure(f"the enemies did not keep A9: {over}")
            probes = [_Probe(client) for client in clients]
        else:
            # 3b. The others fight on, in the same battle on both screens.
            def others_fight_on():
                now = _states(probes, deadline, guard)
                here = [[bool(actor and actor["in_sector"]) for actor in (actor_of(state, merc) for merc in order)]
                        for state in now]
                return now if all(state["ready"] for state in now) and here == [[False, False, True, True]] * 2 else None
            now = wait_for(guard, min(deadline, time.monotonic() + 60), "the battle without the squad", others_fight_on)
            if any(not state["in_combat"] or state["world"] != states[0]["world"] for state in now):
                raise SmokeFailure("the battle did not go on for the others")
            evidence["fights_on"] = {"turn": now[0]["turn_serial"], "team": now[0]["team"]}
            seed_victory(run / "server", now, 1)
            evidence["return"] = return_from_secured_sector(probes, guard, server, timeout)["secured_sector"]
            guard = qualification_guard(server, clients, planned_reconnects=1)
            probes = [_Probe(client) for client in clients]

        # 4. On the map: the squad is on the road to A10, or there already.
        def there(group):
            return not group["between"] and (group["x"], group["y"], group["z"]) == (*DESTINATION, 0)

        def out(snapshot):
            groups = snapshot["groups"][0]["groups"]
            return (snapshot["campaign"][0]["phase"] == 2 and
                    any(on_the_road(group) or there(group) for group in groups if group["members"]))
        travelling = wait_shared(probes, guard, timeout, out)
        group = next(group for group in travelling["groups"][0]["groups"] if on_the_road(group) or there(group))
        evidence["on_the_map"] = group
        if len(group["members"]) != leaving:
            raise SmokeFailure(f"another squad left: {group}")
        # Stock lets five minutes pass when the last one leaves a battle, as long as the walk
        # to A10 takes: they may be there by now, but not before that time.
        if nobody_stays and not on_the_road(group) and over["minute"] - seeded["minute"] < accepted[0][3]:
            raise SmokeFailure(f"the squad jumped to A10: {group}")
        if standing and not any((g["x"], g["y"]) == (9, 1) and not g["between"] for g in travelling["groups"][0]["groups"]):
            raise SmokeFailure("the ones who fought on are not in A9")

        # 5. The time leader runs the clock: the squad arrives, in A10's battle if enemies hold it.
        def arrived(snapshot):
            arrival = snapshot["campaign"][0]["arrival"]
            return ((arrival["stage"] == 2 and (arrival["x"], arrival["y"]) == DESTINATION) or
                    any(there(g) and [g["slot"], g["inc"]] == [group["slot"], group["inc"]] for g in snapshot["groups"][0]["groups"]))
        if not arrived(travelling):
            leader = next(index for index, value in enumerate(travelling["campaign"]) if value["local_leader"])
            apply_time(probes[leader], 4, time.monotonic() + timeout, guard)
            travelling = wait_shared(probes, guard, timeout, arrived)
        evidence["arrival"] = travelling["campaign"][0]["arrival"]
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print("PASS: " + {
            "all": f"the whole squad walked out of A9 over its east edge; Cancel first sent nothing; the "
                   f"{seeded['enemies']} enemies kept the sector and the squad reached A10.",
            "split": "two mercs walked out of the fight in A9 and the unconscious one stayed; the battle went on for the "
                     "other two, who won it (seeded), and the squad that left reached A10.",
            "fallen": f"three mercs walked out of the fight in A9 and left only an unconscious one: both players were told "
                      f"that the battle was lost, the {seeded['enemies']} enemies kept the sector and the three reached A10.",
        }[args.mode], flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed retreat failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "retreat-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
