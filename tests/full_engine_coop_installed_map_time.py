#!/usr/bin/env python3
"""Installed strategic-map time probe (S3): stock's bottom panel on the co-op client.

After the starter victory at A9 both clients show the stock strategic map with
stock's bottom panel under it: the clock, the time-compression arrows with the
speed text between them, and the balance, all drawn from the server's status.
The time leader works time the stock way:
1. the other player's arrows are grayed, and its click sends nothing;
2. the leader's '>' starts time at 5 minutes per second and a second '>'
   makes it 30;
3. a click on the speed text stops time, and stock's Space resumes it at the
   kept 30 (the server's pause forgets the speed; the client keeps it, as stock);
4. stock's '-' key steps back to 5, and '<' at 5 minutes stops time again.
Stock's pause (S5a, S5c): a click on the clock pauses running time, and both
clients show stock's "Game Paused" box with the clock reading the same; the
other player's click and key leave it; the leader's next key ('-', which would
otherwise step back) unpauses, back at 30. Stock's Pause key on the stopped
clock shows the box again, and the leader's click on it unpauses with time
still stopped: stock's unpause puts time back as it was.
Each step is checked on the server's replicated status (both clients agree)
and in what both panels drew: the speed text and the arrows' frames, and at the
end the stopped clock. Queued Screen input, not physical OS input or pixels. --miss-arrow is the negative control: the leader clicks just beside
'>', on the panel, and time never starts.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import query, wait_shared, wait_ui
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_drassen_leg import A9, STRATEGIC, Leg
from full_engine_coop_installed_map_travel import map_state, screenshot, set_resolution, wait_map
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
# Stock's arrow frames (map_screen_bottom_arrows.sti): grayed, normal, pressed.
FASTER_GRAYED, FASTER_NORMAL = 10, 1
SLOWER_GRAYED, SLOWER_NORMAL = 9, 0
# CoopCampaignTimeAction / CoopCampaignTimeOutcome.
PAUSE, FIVE, THIRTY, SIXTY, PLAYER_PAUSE, PLAYER_UNPAUSE = 1, 2, 3, 4, 5, 6
APPLIED = 1
HELD_TEXT = "The other player holds the time controls."
# Stock's compression levels (TIME_COMPRESS_*): 5, 30 and 60 minutes per second.
LEVEL = {FIVE: 2, THIRTY: 3, SIXTY: 4}
# Stock's exit buttons under the map (S3e), in its MAP_EXIT_TO_* order, and
# their frames in map_border_buttons.sti: normal and pressed. A disabled one
# is drawn normal with stock's hatch over it.
EXITS = ("laptop", "tactical", "options")
EXIT_NORMAL, EXIT_PRESSED = (6, 7, 18), (15, 16, 19)


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--client-resolution", type=int,
                        help="evidence only: the clients' SCREEN_RESOLUTION (Ja2/local.h ids, e.g. 0 640x480, "
                             "2 800x600, 5 1024x768) instead of the installed Ja2.ini's")
    parser.add_argument("--screenshot", action="store_true",
                        help="evidence only: save the leader's frame while time runs at 30 minutes per second")
    parser.add_argument("--miss-arrow", action="store_true",
                        help="negative control: click just beside the '>' arrow instead of on it")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.client_resolution is not None and not 0 <= args.client_resolution <= 30:
        parser.error("the client resolution must be a Ja2/local.h id")
    return args


def expected_clock(world_seconds):
    """Stock's map clock text for a world time (WORLDTIMESTR: day, hours, minutes)."""
    return f"Day {world_seconds // 86400}, {(world_seconds // 3600) % 24:02d}:{(world_seconds // 60) % 60:02d}"


def middle(rect):
    x, y, width, height = rect
    if width <= 0 or height <= 0:
        raise SmokeFailure(f"the panel reported no area for a control: {rect}")
    return [x + width // 2, y + height // 2]


def panel(probe, guard, deadline, predicate, what, within=20):
    """The panel as last drawn, once `predicate` holds for it."""
    return wait_map(probe, guard, deadline, A9, lambda value: value["shown"] and predicate(value["panel"]),
                    what, within)["panel"]


def exit_works(name):
    """A panel predicate: stock's `name` exit button is drawn working (normal, no hatch)."""
    index = EXITS.index(name)
    return lambda value: (value["frames"] > 0 and not value["exit_hatched"][index] and
                          value["exit_frames"][index] == EXIT_NORMAL[index])


def press_exit(probe, guard, deadline, name, within=20):
    """A left click on one of stock's exit buttons under the map (S3e), once
    it is drawn working: Laptop opens the hiring panel, Tactical has the
    server load the selected squad's sector. The client acts on the release
    over the button, as stock's buttons do. Returns the panel it clicked."""
    shown = panel(probe, guard, deadline, exit_works(name), f"stock's {name} button working", within)
    click(probe, guard, deadline, *middle(shown[f"{name}_rect"]), "LEFT")
    return shown


def expected_frames(is_leader, running):
    """Stock's arrow frames ('>', '<') the probe expects: the leader's '>' works in every state it visits (60 is
    never reached) and its '<' only while time runs; the other player's arrows stay grayed."""
    if not is_leader:
        return FASTER_GRAYED, SLOWER_GRAYED
    return FASTER_NORMAL, SLOWER_NORMAL if running else SLOWER_GRAYED


def panels_show(leg, leader, deadline, speed, running, what):
    """Both clients' panels drew `speed` with the arrows' expected frames."""
    for index, probe in enumerate(leg.probes):
        frames = expected_frames(index == leader, running)
        panel(probe, leg.guard, deadline,
              lambda value, frames=frames: value["speed"] == speed and
              (value["faster_frame"], value["slower_frame"]) == frames,
              f"{what} on {['client-a', 'client-b'][index]}'s panel")


def map_key(probe, guard, deadline, name):
    reply = probe.receive(probe.send("MAP_KEY", name), ("map_key", "error"), deadline, guard)
    if reply.get("kind") != "map_key" or not reply.get("queued"):
        raise SmokeFailure(f"the client refused MAP_KEY {name}: {reply}")


def paused_boxes(leg, deadline, shown, what):
    """Both clients drew stock's "Game Paused" box (S5c), or neither did: the same text in the box and on the
    clock, in a box with an area. Returns both MAP reports' box."""
    boxes = []
    for index, probe in enumerate(leg.probes):
        value = wait_map(probe, leg.guard, deadline, A9,
                         lambda value: value["shown"] and value["paused"]["shown"] == shown and
                         (not shown or (value["paused"]["text"] != "" and value["panel"]["clock"] == value["paused"]["text"]
                                        and min(value["paused"]["rect"][2:]) > 0)),
                         f"{what} on {['client-a', 'client-b'][index]}")
        boxes.append(value["paused"])
    if shown and boxes[0] != boxes[1]:
        raise SmokeFailure(f"the clients drew different paused boxes: {boxes}")
    return boxes


def time_step(leg, leader, deadline, press, action, describe, agreed=None):
    """One time control by the leader: the server applies `action` and both clients agree on the new clock
    (`agreed`, a predicate over a shared snapshot, when the action alone does not say)."""
    probe = leg.probes[leader]
    before = query(probe, "CAMPAIGN_UI", "campaign_ui", deadline, leg.guard)
    earlier = (before["time_result"] or {}).get("request_id", 0)
    press()
    try:
        done = wait_ui(probe, min(deadline, time.monotonic() + 20), leg.guard,
                       lambda value: not value["time_pending"] and value["time_result"] is not None and
                       value["time_result"]["request_id"] > earlier)
    except SmokeFailure:
        raise SmokeFailure(f"{describe}: no time request reached the server") from None
    result = done["time_result"]
    if result["action"] != action or result["outcome"] != APPLIED:
        raise SmokeFailure(f"{describe}: the server answered {result}, not action {action} applied")
    if agreed is not None:
        pass
    elif action == PAUSE:
        agreed = lambda snapshot: all(not value["compression_active"] and not value.get("player_paused")
                                      for value in snapshot["campaign"])
    elif action == PLAYER_PAUSE:
        agreed = lambda snapshot: all(not value["compression_active"] and value.get("player_paused")
                                      for value in snapshot["campaign"])
    else:
        agreed = lambda snapshot: all(value["compression_active"] and value["compression_mode"] == LEVEL[action]
                                      for value in snapshot["campaign"])
    snapshot = wait_shared(leg.probes, leg.guard, 30, agreed)
    return {"action": action, "request_id": result["request_id"],
            "compression_mode": snapshot["campaign"][0]["compression_mode"],
            "compression_active": snapshot["campaign"][0]["compression_active"],
            "player_paused": snapshot["campaign"][0].get("player_paused")}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("map time probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-map-time-"))
    print(f"Installed map time logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
        if name != "server" and args.client_resolution is not None:
            set_resolution(run / name / ja2_ini.name, args.client_resolution)
    evidence = {"qualification_scope": "stock_strategic_map_time_controls", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "negative_control": args.miss_arrow,
                "passed": False}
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
        leg = Leg(server, clients, run, timeout, evidence.setdefault("leg", {}))
        evidence["starter"] = leg.win_here()
        snapshot = wait_shared(leg.probes, leg.guard, timeout,
                               lambda value: value["campaign"][0]["phase"] == STRATEGIC and
                               not value["campaign"][0]["compression_active"])
        leader = [value["local_leader"] for value in snapshot["campaign"]].index(True)
        other = 1 - leader
        evidence["leader"] = ["client-a", "client-b"][leader]
        deadline = time.monotonic() + timeout

        # Both clients drew the panel: the server's clock, stopped time, and
        # the arrows grayed for the other player.
        seconds = snapshot["campaign"][0]["world_seconds"]
        clock = expected_clock(seconds)
        drawn = [panel(probe, leg.guard, deadline, lambda value: value["frames"] > 0 and value["clock"] == clock,
                       f"stock's clock reading {clock}") for probe in leg.probes]
        evidence["clock"] = [value["clock"] for value in drawn]
        evidence["balance"] = [value["balance"] for value in drawn]
        paused_text = drawn[leader]["speed"]
        if not paused_text or drawn[other]["speed"] != paused_text:
            raise SmokeFailure(f"the stopped speed text differs between the clients: {drawn}")
        leader_panel = panel(leg.probes[leader], leg.guard, deadline,
                             lambda value: value["faster_frame"] == FASTER_NORMAL and value["slower_frame"] == SLOWER_GRAYED,
                             "the leader's '>' working and '<' grayed while time is stopped")
        panel(leg.probes[other], leg.guard, deadline,
              lambda value: value["faster_frame"] == FASTER_GRAYED and value["slower_frame"] == SLOWER_GRAYED,
              "both arrows grayed for the player who does not lead time")
        evidence["paused_text"] = paused_text
        faster, slower, speed = (middle(leader_panel[name]) for name in ("faster_rect", "slower_rect", "speed_rect"))
        evidence["controls"] = {"faster": faster, "slower": slower, "speed": speed}

        # 1. The other player's click sends nothing: it shows stock's OK box
        # saying who holds the time controls (S5d), and OK closes it.
        revision = snapshot["campaign"][0]["time_control_revision"]
        click(leg.probes[other], leg.guard, deadline, *faster, "LEFT")
        held = wait_map(leg.probes[other], leg.guard, deadline, A9,
                        lambda value: value["assign"]["message_shown"] and value["assign"]["button_count"] == 1 and
                        value["assign"]["text"] == HELD_TEXT, "stock's box saying who holds the time controls")
        click(leg.probes[other], leg.guard, deadline, *middle(held["assign"]["button"]), "LEFT")
        wait_map(leg.probes[other], leg.guard, deadline, A9, lambda value: not value["assign"]["message_shown"],
                 "the box gone after its OK")
        time.sleep(2)
        quiet = query(leg.probes[other], "CAMPAIGN_UI", "campaign_ui", deadline, leg.guard)
        status = query(leg.probes[leader], "CAMPAIGN", "campaign", deadline, leg.guard)
        if quiet["time_pending"] or quiet["time_result"] is not None or status["compression_active"] or \
                status["time_control_revision"] != revision:
            raise SmokeFailure(f"the other player's click on '>' changed time: {quiet} {status}")
        evidence["other_click_ignored"] = {"box": held["assign"]["text"]}

        # 2. '>' starts time at 5 minutes, a second '>' makes it 30.
        steps = evidence.setdefault("steps", [])
        target = [leader_panel["faster_rect"][0] - 3, faster[1]] if args.miss_arrow else faster
        steps.append(time_step(leg, leader, deadline, lambda: click(leg.probes[leader], leg.guard, deadline, *target, "LEFT"),
                               FIVE, "'>' with time stopped"))
        running = panel(leg.probes[leader], leg.guard, deadline,
                        lambda value: value["speed"] != paused_text and value["slower_frame"] == SLOWER_NORMAL,
                        "the running speed and a working '<'")
        evidence["speed_5"] = running["speed"]
        panels_show(leg, leader, deadline, evidence["speed_5"], True, "5 min/sec")
        steps.append(time_step(leg, leader, deadline, lambda: click(leg.probes[leader], leg.guard, deadline, *faster, "LEFT"),
                               THIRTY, "'>' at 5 minutes"))
        evidence["speed_30"] = panel(leg.probes[other], leg.guard, deadline,
                                     lambda value: value["speed"] not in (paused_text, evidence["speed_5"]),
                                     "the other player's panel showing the new speed")["speed"]
        panels_show(leg, leader, deadline, evidence["speed_30"], True, "30 min/sec")
        if args.screenshot:
            screenshot(leg.probes[leader], leg.guard, deadline)

        # 3. The speed text stops time; Space resumes at the kept speed, 30.
        steps.append(time_step(leg, leader, deadline, lambda: click(leg.probes[leader], leg.guard, deadline, *speed, "LEFT"),
                               PAUSE, "a click on the speed text"))
        panels_show(leg, leader, deadline, paused_text, False, "the speed text's stop")
        steps.append(time_step(leg, leader, deadline, lambda: map_key(leg.probes[leader], leg.guard, deadline, "SPACE"),
                               THIRTY, "stock's Space after a stop at 30 minutes"))
        panels_show(leg, leader, deadline, evidence["speed_30"], True, "Space's resume at the kept 30")

        # 3b. Stock's pause (S5a, S5c): a click on the clock pauses running
        # time, and both clients show stock's "Game Paused" box, the clock
        # reading the same. The other player's click on the box and key leave
        # it; the leader's next key, '-' (which would step back to 5), only
        # unpauses, and time runs again at 30, as it ran.
        clock = middle(leader_panel["clock_rect"])
        evidence["controls"]["clock"] = clock
        steps.append(time_step(leg, leader, deadline, lambda: click(leg.probes[leader], leg.guard, deadline, *clock, "LEFT"),
                               PLAYER_PAUSE, "a click on the clock"))
        panels_show(leg, leader, deadline, paused_text, False, "the clock's pause")
        paused = query(leg.probes[leader], "CAMPAIGN", "campaign", deadline, leg.guard)
        if not paused["paused"]:
            raise SmokeFailure(f"the click on the clock stopped time without pausing the game: {paused}")
        boxes = paused_boxes(leg, deadline, True, "stock's Game Paused box after the click on the clock")
        evidence["paused_box"] = boxes[0]
        revision = paused["time_control_revision"]
        click(leg.probes[other], leg.guard, deadline, *middle(boxes[other]["rect"]), "LEFT")
        map_key(leg.probes[other], leg.guard, deadline, "MINUS")
        time.sleep(2)
        quiet = query(leg.probes[other], "CAMPAIGN_UI", "campaign_ui", deadline, leg.guard)
        status = query(leg.probes[leader], "CAMPAIGN", "campaign", deadline, leg.guard)
        if quiet["time_pending"] or quiet["time_result"] is not None or not status.get("player_paused") or \
                status["time_control_revision"] != revision:
            raise SmokeFailure(f"the other player's click or key changed the paused game: {quiet} {status}")
        # Their key says who holds the time controls, over the paused game; OK takes that box away.
        why = wait_map(leg.probes[other], leg.guard, deadline, A9, lambda value: value["assign"]["message_shown"] and
                       value["assign"]["text"] == "The other player holds the time controls.",
                       "who holds the time controls")["assign"]
        click(leg.probes[other], leg.guard, deadline, *middle(why["button"]), "LEFT")
        paused_boxes(leg, deadline, True, "the box still standing after the other player's click and key")
        evidence["other_unpause_ignored"] = True
        steps.append(time_step(leg, leader, deadline, lambda: map_key(leg.probes[leader], leg.guard, deadline, "MINUS"),
                               PLAYER_UNPAUSE, "the leader's '-' on the paused game",
                               lambda snapshot: all(value["compression_active"] and value["compression_mode"] == LEVEL[THIRTY]
                                                    and not value.get("player_paused") for value in snapshot["campaign"])))
        panels_show(leg, leader, deadline, evidence["speed_30"], True, "the unpause back at the kept 30")
        paused_boxes(leg, deadline, False, "the box gone after the unpause")

        # 4. '-' steps back to 5; '<' at 5 minutes stops time.
        steps.append(time_step(leg, leader, deadline, lambda: map_key(leg.probes[leader], leg.guard, deadline, "MINUS"),
                               FIVE, "stock's '-' at 30 minutes"))
        panels_show(leg, leader, deadline, evidence["speed_5"], True, "'-' back to 5")
        steps.append(time_step(leg, leader, deadline, lambda: click(leg.probes[leader], leg.guard, deadline, *slower, "LEFT"),
                               PAUSE, "'<' at 5 minutes"))
        panels_show(leg, leader, deadline, paused_text, False, "'<' stopping time at 5")
        final = query(leg.probes[leader], "CAMPAIGN", "campaign", deadline, leg.guard)
        evidence["world_seconds"] = [seconds, final["world_seconds"]]
        if final["world_seconds"] <= seconds:
            raise SmokeFailure(f"the campaign clock did not advance while time ran: {seconds} -> {final['world_seconds']}")
        stopped = expected_clock(final["world_seconds"])
        evidence["clock_after"] = [panel(probe, leg.guard, deadline, lambda value: value["clock"] == stopped,
                                         f"the stopped clock reading {stopped}")["clock"] for probe in leg.probes]

        # 5. Stock's Pause key on the stopped clock (S5c) shows the box again;
        # the leader's click on it unpauses with time still stopped, as stock's
        # unpause leaves the compression as it was.
        steps.append(time_step(leg, leader, deadline, lambda: map_key(leg.probes[leader], leg.guard, deadline, "PAUSE"),
                               PLAYER_PAUSE, "stock's Pause key on the stopped clock"))
        boxes = paused_boxes(leg, deadline, True, "stock's Game Paused box over the stopped clock")
        steps.append(time_step(leg, leader, deadline,
                               lambda: click(leg.probes[leader], leg.guard, deadline, *middle(boxes[leader]["rect"]), "LEFT"),
                               PLAYER_UNPAUSE, "the leader's click on the box",
                               lambda snapshot: all(not value["compression_active"] and value["paused"] and
                                                    not value.get("player_paused") for value in snapshot["campaign"])))
        paused_boxes(leg, deadline, False, "the box gone with time still stopped")
        panels_show(leg, leader, deadline, paused_text, False, "time still stopped after the unpause")
        evidence["clock_unpaused"] = [panel(probe, leg.guard, deadline, lambda value: value["clock"] == stopped,
                                            f"the clock reading {stopped} again")["clock"] for probe in leg.probes]

        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        print(f"PASS: both clients drew stock's map panel (clock {evidence['clock'][0]}, balance "
              f"{evidence['balance'][0]}); the other player's click did nothing; the leader's '>' ran time at 5 "
              f"then 30 min/sec ({evidence['speed_5']!r}, {evidence['speed_30']!r}), the speed text stopped it, "
              f"Space resumed at the kept 30, a click on the clock paused it under stock's "
              f"{evidence['paused_box']['text']!r} box (the other player's click and key left it, the leader's '-' "
              f"resumed at 30), '-' stepped back to 5 and '<' stopped it, each on both panels; "
              f"both clocks stopped at {evidence['clock_after'][0]}; the Pause key's box over the stopped clock went "
              f"with the leader's click, time still stopped.",
              flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed map time failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "map-time-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
