#!/usr/bin/env python3
"""Installed strategic-map travel probe (S1): stock's route plotting on the co-op client.

After the starter victory at A9 both clients show the stock strategic map. One
player orders travel the stock way, with the mouse:
1. a click on the squad's sector (A9) starts the plot; stock's route arrows
   follow the mouse (the map reports the route it draws) under stock's foot
   cursor;
2. a right click cancels, as in stock;
3. a click on the destination plots the route and asks for a second click
   (stock's checkmark cursor over it); nothing goes to the server yet;
4. the second click sends the campaign's travel order: the server applies it
   and the squad leaves along the route the map showed (its first step).
Queued Screen input, not physical OS input or pixels. --no-confirm-click is the
negative control: without the second click no order goes out and the probe fails.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import group_with_id, paired_query, query, require_applied, wait_shared, wait_ui
from full_engine_coop_installed_cursor import MAP_CONFIRM, MAP_FOOT, NORMAL, click
from full_engine_coop_installed_drassen_leg import A9, D13, STRATEGIC, TRAVEL, Leg
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
# A sector the plot may cross on its way: the probe hovers it before the
# destination, and right-clicks the plot away there.
DETOUR = [10, 2]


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
                        help="evidence only: save the acting client's frame while it asks for the second click")
    parser.add_argument("--no-confirm-click", action="store_true",
                        help="negative control: plot the route but never click the destination a second time")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.client_resolution is not None and not 0 <= args.client_resolution <= 30:
        parser.error("the client resolution must be a Ja2/local.h id")
    return args


def set_resolution(ini, resolution):
    """The client's Ja2.ini with SCREEN_RESOLUTION replaced (the run root's own copy)."""
    text = ini.read_text(encoding="utf-8", errors="surrogateescape")
    patched, count = re.subn(r"(?m)^(\s*SCREEN_RESOLUTION\s*=\s*)\d+", rf"\g<1>{resolution}", text)
    if count != 1:
        raise SmokeFailure(f"{ini} has {count} SCREEN_RESOLUTION lines")
    ini.write_text(patched, encoding="utf-8", errors="surrogateescape")


def map_state(probe, guard, deadline, sector):
    reply = probe.receive(probe.send("MAP", *sector), ("map", "error"), deadline, guard)
    if reply.get("kind") != "map":
        raise SmokeFailure(f"the client refused MAP {sector}: {reply}")
    return reply


def wait_map(probe, guard, deadline, sector, predicate, what, within=20):
    until = min(deadline, time.monotonic() + within)
    seen = None
    while time.monotonic() < until:
        seen = map_state(probe, guard, deadline, sector)
        if predicate(seen):
            return seen
        time.sleep(0.1)
    raise SmokeFailure(f"the strategic map never showed {what}: {seen}")


def centre(probe, guard, deadline, sector):
    shown = wait_map(probe, guard, deadline, sector, lambda value: value["shown"] and value["centre"][0] >= 0,
                     f"sector {sector} on the screen")
    return shown["centre"]


def mouse_at(probe, guard, deadline, point):
    reply = probe.receive(probe.send("MOUSE_AT", *point), ("mouse_at", "error"), deadline, guard)
    if reply.get("kind") != "mouse_at":
        raise SmokeFailure(f"the client refused MOUSE_AT {point}: {reply}")


def route_to(target, squad):
    """The plot asks for the route from the squad to `target`, and the renderer drew exactly that route."""
    return lambda value: (value["plotting"] and value["hovered"] == target and len(value["route"]) > 1 and
                          value["route"][0] == squad and value["route"][-1] == target and
                          value["drawn_route"] == value["route"])


def prompt_placed(prompt, middle_y, row):
    """Stock's confirm prompt is shown 100 px below the map's middle for a destination in rows A-G, above it otherwise."""
    return prompt["shown"] and (prompt["y"] > middle_y if row < 8 else prompt["y"] < middle_y)


def screenshot(probe, guard, deadline):
    reply = probe.receive(probe.send("SCREENSHOT"), ("screenshot", "error"), deadline, guard)
    if reply.get("kind") != "screenshot":
        raise SmokeFailure(f"the client refused SCREENSHOT: {reply}")
    time.sleep(1)


def plot_travel(probe, guard, timeout, squad, target, confirm, evidence, capture=False):
    """One player's stock map order with the mouse; returns (group, route, receipt)."""
    deadline = time.monotonic() + timeout
    ui = wait_ui(probe, deadline, guard, lambda value: value["ready"] and value["enabled"] and
                 not value["action_pending"] and value["decision"] == 0)
    start, detour, goal = (centre(probe, guard, deadline, sector) for sector in (squad, DETOUR, target))
    evidence["screen"] = {"squad": start, "detour": detour, "destination": goal}
    middle_y = (centre(probe, guard, deadline, [1, 1])[1] + centre(probe, guard, deadline, [16, 16])[1]) // 2

    # 1. The squad's sector starts the plot; the route follows the mouse.
    click(probe, guard, deadline, *start, "LEFT")
    plotting = wait_map(probe, guard, deadline, target,
                        lambda value: value["plotting"] and not value["confirming"] and value["from"] == squad and
                        not value["prompt"]["shown"],
                        "a plot from the squad's sector, no prompt yet")
    group = plotting["group"]
    mouse_at(probe, guard, deadline, detour)
    wait_map(probe, guard, deadline, target, lambda value: route_to(DETOUR, squad)(value) and value["cursor"] == MAP_FOOT,
             "the route to the mouse under stock's foot cursor")

    # 2. A right click cancels.
    click(probe, guard, deadline, *detour, "RIGHT")
    wait_map(probe, guard, deadline, target, lambda value: not value["plotting"], "the plot cancelled")
    evidence["right_click_cancelled"] = True

    # 3. Again from the squad; a click on the destination plots and asks again.
    earlier = (ui["action_result"] or {}).get("request_id", 0)
    click(probe, guard, deadline, *start, "LEFT")
    wait_map(probe, guard, deadline, target, lambda value: value["plotting"] and value["group"] == group,
             "the plot started again")
    click(probe, guard, deadline, *goal, "LEFT")
    clicked = time.monotonic()
    confirming = wait_map(probe, guard, deadline, target,
                          lambda value: route_to(target, squad)(value) and value["confirming"] and
                          value["destination"] == target and value["cursor"] == MAP_CONFIRM,
                          "the plotted route and stock's checkmark over its end")
    route = confirming["route"]
    evidence["route_shown"] = route
    prompted = wait_map(probe, guard, deadline, target,
                        lambda value: value["confirming"] and prompt_placed(value["prompt"], middle_y, target[1]),
                        "stock's confirm prompt in the map, on the side stock puts it")
    evidence["prompt"] = dict(prompted["prompt"], map_middle_y=middle_y)
    if capture:
        screenshot(probe, guard, deadline)
    # Stock's map message goes after 1000 ms + 50 ms per character (about 6 s
    # here); the route keeps waiting for its click under the checkmark.
    wait_map(probe, guard, deadline, target,
             lambda value: value["confirming"] and not value["prompt"]["shown"] and value["cursor"] == MAP_CONFIRM,
             "stock's prompt gone after its time, the route still waiting for the click", within=15)
    evidence["prompt_hidden_after_s"] = round(time.monotonic() - clicked, 1)
    if evidence["prompt_hidden_after_s"] < 4:
        raise SmokeFailure(f"the prompt went after {evidence['prompt_hidden_after_s']} s, before stock's time")
    before = query(probe, "CAMPAIGN_UI", "campaign_ui", deadline, guard)
    if before["action_pending"] or (before["action_result"] or {}).get("request_id", 0) != earlier:
        raise SmokeFailure("the first click on the destination already sent an order")

    # 4. The second click on the destination sends the travel order.
    if confirm:
        click(probe, guard, deadline, *goal, "LEFT")
    try:
        done = wait_ui(probe, min(deadline, time.monotonic() + 20), guard,
                       lambda value: not value["action_pending"] and value["action_result"] is not None and
                       value["action_result"]["request_id"] > earlier)
    except SmokeFailure:
        raise SmokeFailure("no travel order reached the server after the plot") from None
    require_applied(done["action_result"], before, TRAVEL, group, target)
    after = wait_map(probe, guard, deadline, target,
                     lambda value: not value["plotting"] and not value["drawn_route"] and value["cursor"] == NORMAL and
                     not value["prompt"]["shown"],
                     "the plot ended, its route and prompt gone and the plain arrow back")
    evidence["plot_after_order"] = {"plotting": after["plotting"], "cursor": after["cursor"],
                                    "drawn_frames": after["drawn_frames"]}
    return group, route, done["action_result"]


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("map travel probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-map-travel-"))
    print(f"Installed map travel logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
        if name != "server" and args.client_resolution is not None:
            set_resolution(run / name / ja2_ini.name, args.client_resolution)
    evidence = {"qualification_scope": "stock_strategic_map_mouse_travel_order", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "negative_control": args.no_confirm_click,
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
        snapshot = wait_shared(leg.probes, leg.guard, timeout, lambda value: value["campaign"][0]["phase"] == STRATEGIC)
        squads = [group for group in snapshot["groups"][0]["groups"]
                  if [group["x"], group["y"]] == A9 and not group["between"] and group["members"]]
        if not squads:
            raise SmokeFailure(f"no squad stands at A9 after the starter victory: {snapshot['groups'][0]}")
        deadline = time.monotonic() + timeout
        evidence["both_show_map"] = [wait_map(probe, leg.guard, deadline, A9, lambda value: value["shown"] and
                                              value["drawn_frames"] > 0, "the map drawn")["shown"]
                                     for probe in leg.probes]
        if not all(evidence["both_show_map"]):
            raise SmokeFailure(f"not both clients show the strategic map: {evidence['both_show_map']}")

        group, route, receipt = plot_travel(leg.probes[0], leg.guard, timeout, A9, D13, not args.no_confirm_click,
                                            evidence, args.screenshot)
        evidence["receipt"] = receipt
        # The squad leaves along the route the map showed.
        while True:
            snapshot = wait_shared(leg.probes, leg.guard, timeout, lambda value: True)
            moved = group_with_id(snapshot, group)
            if [moved["destination_x"], moved["destination_y"]] == D13 and moved["between"]:
                break
            if time.monotonic() > deadline:
                raise SmokeFailure(f"the ordered squad never left A9 for D13: {moved}")
            time.sleep(0.2)
        first_step = [moved["next_x"], moved["next_y"]]
        evidence["server_first_step"] = first_step
        if first_step != route[1]:
            raise SmokeFailure(f"the squad left for {first_step}, not along the route the map showed {route}")

        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        print(f"PASS: both clients drew the stock strategic map; a click on A9 started the plot, the route arrows "
              f"followed the mouse, a right click cancelled, a click on D13 plotted {route} with stock's checkmark, "
              f"and the second click sent the travel order; the server applied it and the squad left for "
              f"{first_step}.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed map travel failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "map-travel-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
