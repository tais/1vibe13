"""Installed secured-sector hold and shared return through queued Screen input.

After a native victory the server keeps the sector loaded for peaceful play
instead of returning to the map immediately. M shows a player the map alone, the
sector stays loaded; what only the map can do asks there for the shared return,
and Enter confirms it. This proves queued Screen input
and replicated state only; it does not prove physical OS input or painted text.
"""
import time

from full_engine_coop_installed_process_smoke import SmokeFailure, log_text

SECURED_MARKER = "[dedicated] co-op sector secured; peaceful tactical play ("
RETURNING_MARKER = "[dedicated] secured sector returning to the strategic map"
UI_KEYS = {"request", "kind", "ready", "session", "control_revision", "groups_revision",
           "sector", "armed", "exit_armed", "exit_group", "edge_armed", "edge", "bandage_armed", "enabled", "pending",
            "ui_message", "box", "item_box", "money_box", "item_lists", "menu", "exit_tile", "exit_walking", "map_view", "map_panel"}
# RETURN_MAP_INPUT's keys: m, Enter, Esc, and - (a time key).
MAP_KEY, YES_KEY, NO_KEY, TIME_KEY = 1, 2, 3, 4
# Stock's YES/NO box asks before the shared return (11.24).
RETURN_TEXT = "Go back to the map? Every player leaves this sector."
# Stock's "Exiting Sector" menu (11.26): its buttons, and its options as stock opens
# it for a squad that stands together with nobody else in the sector (word, on,
# enabled): the squad leaves whole, and the check box stands locked to where it
# goes (stock's "Go to Sector" for an exit grid or a town crossing, "Go to Map" for
# any other crossing). The single merc can be chosen, unless the squad is that merc.
EXIT_MENU_LABELS = ["OK", "Cancel"]
GO_TO_SECTOR, GO_TO_MAP = "Go to Sector", "Go to Map"


def exit_menu_options(load_word, single=True):
    return [["Selected Merc", False, single], ["All Mercs in Squad", True, True], [load_word, True, False]]


def wait_exit_menu(probe, guard, deadline, opened, load_word, taken_already):
    """Polls until stock's exit menu stands for the exit `opened(ui)` names,
    with stock's words and states and nobody gone. Returns the ui."""
    ui = {}
    until = min(deadline, time.monotonic() + 15)
    while time.monotonic() < until:
        if taken_already():
            raise SmokeFailure("the click took the exit; stock's exit menu asks first")
        ui = _ui(probe, deadline, guard)
        if ui.get("ready") is True and opened(ui) and ui["menu"]["shown"]:
            break
        time.sleep(0.1)
    else:
        raise SmokeFailure(f"the click did not open stock's exit menu: {ui}")
    menu = ui["menu"]
    if menu["labels"] != EXIT_MENU_LABELS or menu["options"] not in (exit_menu_options(load_word),
                                                                     exit_menu_options(load_word, single=False)):
        raise SmokeFailure(f"stock's exit menu showed {menu['labels']} {menu['options']}, "
                           f"not {EXIT_MENU_LABELS} {exit_menu_options(load_word)}")
    for name in ("rect", "ok", "cancel"):
        if len(menu[name]) != 4 or menu[name][2] <= 0 or menu[name][3] <= 0:
            raise SmokeFailure(f"stock's exit menu reported no {name} area: {menu}")
    if ui["box"]["shown"]:
        raise SmokeFailure("a message box stood with stock's exit menu")
    return ui


def press_exit_button(probe, guard, deadline, ui, button):
    """Clicks the menu's "ok" or "cancel" button as the last frame drew it."""
    # Imported here: the cursor probe's module imports this one's neighbours.
    from full_engine_coop_installed_cursor import click
    x, y, width, height = ui["menu"][button]
    click(probe, guard, deadline, x + width // 2, y + height // 2, "LEFT")


def press_exit_ok(probe, guard, deadline, ui):
    """Clicks the menu's OK as the last frame drew it."""
    press_exit_button(probe, guard, deadline, ui, "ok")


def _secured_marker_sectors(server):
    sectors = []
    for line in log_text(server).splitlines():
        if line.startswith(SECURED_MARKER) and line.endswith(")"):
            value = line[len(SECURED_MARKER):-1]
            if value.isdigit() and int(value) > 0:
                sectors.append(int(value))
    return sectors


def _ui(probe, deadline, guard):
    request = probe.send("RETURN_MAP_UI")
    answer = probe.receive(request, "return_map_ui", deadline, guard)
    if answer.get("ready") is True and set(answer) != UI_KEYS:
        raise SmokeFailure("return-to-map Screen observation has an unexpected shape")
    if answer.get("ready") is not True and set(answer) != {"request", "kind", "ready"}:
        raise SmokeFailure("unready return-to-map observation must carry no stale controls")
    return answer


def _asked(ui):
    return (int(ui["armed"]) | (2 if ui["exit_armed"] else 0) | (4 if ui["edge_armed"] else 0) |
            (8 if ui["bandage_armed"] else 0))


def _input(probe, ui, key, deadline, guard):
    mask, sector = _asked(ui), ui["sector"]
    for _ in range(20):
        request = probe.send("RETURN_MAP_INPUT", ui["session"], ui["control_revision"], ui["groups_revision"],
                             sector, mask, key)
        answer = probe.receive(request, ("return_map_input", "error"), deadline, guard)
        if answer.get("kind") == "return_map_input":
            break
        # Nothing was queued: a revision moved on since the look, or the last key
        # was still in the queue. Look again, as long as the question is the same.
        time.sleep(0.05)
        ui = _ui(probe, deadline, guard)
        if not ui["ready"] or ui["sector"] != sector or _asked(ui) != mask:
            raise SmokeFailure(f"the secured-sector controls changed before key {key}: {ui}")
    if (answer.get("queued") is not True or answer.get("key") != key or
            answer.get("queued_events") != 2):
        raise SmokeFailure("Screen driver did not queue one exact return-to-map key pair")
    return answer


def return_from_secured_sector(probes, guard, server, timeout_seconds, hold_seconds=3.0, actor_index=1, previous=0):
    """Observe the held secured sector on both clients, then return through one of them.

    `previous` is the last secured-sector token already handled in this server log."""
    deadline = time.monotonic() + timeout_seconds
    returns_before = log_text(server).count(RETURNING_MARKER)
    sector = None
    while time.monotonic() < deadline and sector is None:
        guard()
        fresh = [value for value in _secured_marker_sectors(server) if value > previous]
        if fresh:
            sector = fresh[-1]
        else:
            time.sleep(0.05)
    if sector is None:
        raise SmokeFailure("the sector was not secured for peaceful play")
    views = None
    while time.monotonic() < deadline:
        views = [_ui(probe, deadline, guard) for probe in probes]
        # The two are asked one after the other: a revision that moves in between
        # is no disagreement, so they are asked again.
        if all(view["ready"] and view["sector"] == sector and view["enabled"] and not view["pending"]
               and not view["armed"] for view in views) and \
                len({(view["session"], view["control_revision"]) for view in views}) == 1:
            break
        time.sleep(0.05)
    else:
        raise SmokeFailure(f"both clients did not expose the same secured sector: {views}")
    # The sector must stay loaded without any input: the old behavior unloaded
    # it immediately after victory.
    held_until = time.monotonic() + hold_seconds
    samples = 0
    while time.monotonic() < held_until:
        current = [_ui(probe, deadline, guard) for probe in probes]
        if any(not view["ready"] or view["sector"] != sector for view in current):
            raise SmokeFailure("secured sector did not stay loaded for peaceful play")
        if log_text(server).count(RETURNING_MARKER) != returns_before:
            raise SmokeFailure("server returned to the map without an explicit shared request")
        samples += 1
        time.sleep(0.2)
    actor = probes[actor_index]
    _input(actor, _ui(actor, deadline, guard), MAP_KEY, deadline, guard)
    while time.monotonic() < deadline:
        viewed = _ui(actor, deadline, guard)
        if viewed["ready"] and viewed["map_view"]:
            break
        time.sleep(0.05)
    else:
        raise SmokeFailure("m did not show the map over the loaded sector")
    if viewed["armed"] or viewed["box"]["shown"] or any(
            _ui(probe, deadline, guard).get("map_view") for probe in probes if probe is not actor):
        raise SmokeFailure(f"m is one player's look at the map and asks nothing: {viewed}")
    _input(actor, viewed, TIME_KEY, deadline, guard)
    while time.monotonic() < deadline:
        armed = _ui(actor, deadline, guard)
        if armed["ready"] and armed["armed"] and armed["box"]["shown"]:
            break
        time.sleep(0.05)
    else:
        raise SmokeFailure("a time key did not open stock's YES/NO box for the return to the map")
    if armed["box"]["text"] != RETURN_TEXT or armed["box"]["button_count"] != 2:
        raise SmokeFailure(f"the return's box is not stock's YES/NO box asking {RETURN_TEXT!r}: {armed['box']}")
    if log_text(server).count(RETURNING_MARKER) != returns_before:
        raise SmokeFailure("arming alone must not return to the map")
    _input(actor, armed, YES_KEY, deadline, guard)
    while time.monotonic() < deadline:
        guard()
        if log_text(server).count(RETURNING_MARKER) > returns_before:
            break
        time.sleep(0.05)
    else:
        # Name the client's own receipt so a refusal is diagnosable.
        detail = ""
        try:
            request = actor.send("CAMPAIGN_UI")
            answer = actor.receive(request, "campaign_ui", time.monotonic() + 10, guard)
            detail = f": client action_pending={answer.get('action_pending')} result={answer.get('action_result')}"
        except Exception as error:  # diagnostic only
            detail = f": no client receipt ({error})"
        raise SmokeFailure("confirmed return-to-map did not reach the server" + detail)
    return {"secured_sector": sector, "views": views, "hold_samples": samples,
            "hold_seconds": hold_seconds, "returning_client_index": actor_index,
            "armed_view": armed, "physical_input_verified": False, "paint_verified": False}


def _parse_arguments(argv=None):
    import argparse
    from pathlib import Path
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=root / "build/full_engine_coop_installed_entry",
                        help="test-only host; seeds only enemy incapacitation after the shipping starter battle begins")
    parser.add_argument("--server-executable", type=Path,
                        default=root / "build/JA2_ENGLISH.app/Contents/MacOS/JA2_ENGLISH", help="shipping cold Resume host")
    parser.add_argument("--client-executable", type=Path, default=root / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=root.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def main(argv=None):
    """Starter battle -> seeded native victory -> held secured sector with real movement ->
    shared Screen-input return -> post-combat checkpoint -> shipping cold Resume."""
    import json
    import tempfile
    from pathlib import Path
    from full_engine_coop_installed_campaign import paired_query, qualification_guard, wait_ui
    from full_engine_coop_installed_controlled_battle_return import write_trigger
    from full_engine_coop_installed_movement import _Probe, _states, certify_two_client_movement
    from full_engine_coop_installed_process_smoke import (
        READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor,
        client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
        process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
    )
    args = _parse_arguments(argv)
    fixture, shipping, client_exe = (path.resolve(strict=True) for path in
                                      (args.fixture_executable, args.server_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry" or shipping.name != "JA2_ENGLISH":
        raise SmokeFailure("peaceful sector requires the test-only starter host and a separate shipping Resume host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-peaceful-sector-"))
    print(f"Installed peaceful-sector logs: {run}", flush=True)
    names = ("server", "client-a", "client-b", "server-resume")
    for name in names:
        make_run_root(run / name, ja2_ini, configuration, roots)
    for name in ("server-state", "client-a-state", "client-b-state"):
        make_private_directory(run / name)
    evidence = {"qualification_scope": "seeded_native_starter_victory_secured_sector", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "unseeded_combat_verified": False,
                "secured_sector_hold_verified": False, "peaceful_movement_verified": False,
                "shared_return_verified": False, "strategic_checkpoint_verified": False, "peaceful_entry_verified": False,
                "shipping_cold_resume_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory"))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", args.timeout_seconds)
        wait_for_marker(server, "[co-op controlled battle] armed; starter battle victory trigger required", args.timeout_seconds)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], args.timeout_seconds)
        guard = qualification_guard(server, clients)
        probes = [_Probe(client) for client in clients]
        deadline = time.monotonic() + args.timeout_seconds
        states = _states(probes, deadline, guard)
        evidence["trigger"] = write_trigger(run / "server", "starter-victory", states)
        wait_for_marker(server, "[co-op controlled battle] seeded outcome=starter-victory", args.timeout_seconds)
        evidence["peaceful_movement"] = certify_two_client_movement(clients, server, args.timeout_seconds)
        evidence["peaceful_movement_verified"] = True
        if RETURNING_MARKER in log_text(server):
            raise SmokeFailure("server left the secured sector during peaceful movement")
        print("Secured sector stayed loaded; both clients moved authoritatively in peaceful play.", flush=True)
        ready_before = [log_text(client).count(READY_MARKER) for client in clients]
        # The movement certifier used its own request streams; start fresh ones.
        probes = [_Probe(client) for client in clients]
        evidence["peaceful_return"] = return_from_secured_sector(probes, guard, server, args.timeout_seconds)
        evidence["secured_sector_hold_verified"] = evidence["shared_return_verified"] = True
        wait_for_marker(server, "[dedicated] post-combat strategic checkpoint committed; admission reopened", args.timeout_seconds)
        evidence["strategic_checkpoint_verified"] = True
        # The shared return disconnected both clients on purpose.
        guard = qualification_guard(server, clients, planned_reconnects=1)
        deadline = time.monotonic() + args.timeout_seconds
        while time.monotonic() < deadline and any(
                log_text(client).count(READY_MARKER) <= count for client, count in zip(clients, ready_before)):
            time.sleep(0.1)
        probes = [_Probe(client) for client in clients]
        # A client prints its ready line just before its first campaign status
        # lands; wait for both to report one.
        campaigns = paired_query(probes, "CAMPAIGN", "campaign", deadline, guard)
        while time.monotonic() < deadline and not all(campaign.get("ready") for campaign in campaigns):
            time.sleep(0.1)
            campaigns = paired_query(probes, "CAMPAIGN", "campaign", deadline, guard)
        if any(campaign.get("phase") != 2 for campaign in campaigns):
            raise SmokeFailure("clients did not return to shared strategic play after the secured sector")
        evidence["returned_campaigns"] = campaigns
        # Re-enter the same now player-held sector peacefully from the map.
        wait_ui(probes[0], time.monotonic() + args.timeout_seconds, guard,
                lambda value: value["ready"] and value["enabled"] and value["decision"] == 0 and
                value["selected"] != [0, 0] and not value["action_pending"])
        checkpoints_before = log_text(server).count("[dedicated] post-combat strategic checkpoint committed")
        ready_before = [log_text(client).count(READY_MARKER) for client in clients]
        # Stock's Tactical button under the map enters the selected squad's sector (S3e).
        from full_engine_coop_installed_map_time import press_exit
        press_exit(probes[0], guard, time.monotonic() + args.timeout_seconds, "tactical")
        wait_for_marker(server, "[dedicated] peaceful sector entered (9,1,0)", args.timeout_seconds)
        wait_for_markers([(server, TACTICAL_SERVER_MARKER), (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], args.timeout_seconds)
        probes = [_Probe(client) for client in clients]
        guard = qualification_guard(server, clients, planned_reconnects=2)
        evidence["reentered_return"] = return_from_secured_sector(
            probes, guard, server, args.timeout_seconds, actor_index=0,
            previous=evidence["peaceful_return"]["secured_sector"])
        deadline = time.monotonic() + args.timeout_seconds
        while (time.monotonic() < deadline and
               log_text(server).count("[dedicated] post-combat strategic checkpoint committed") <= checkpoints_before):
            time.sleep(0.1)
        if log_text(server).count("[dedicated] post-combat strategic checkpoint committed") <= checkpoints_before:
            raise SmokeFailure("peacefully entered sector did not return to a strategic checkpoint")
        evidence["peaceful_entry_verified"] = True
        print("Peaceful re-entry from the map secured A9 again and returned through client A.", flush=True)
        while time.monotonic() < deadline and any(
                log_text(client).count(READY_MARKER) <= count for client, count in zip(clients, ready_before)):
            time.sleep(0.1)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        resume_port = free_loopback_port()
        resumed = supervisor.start("server-resume", server_command(shipping, run / "server-state", resume_port, "resume"),
                                   run / "server-resume", environment)
        wait_for_marker(resumed, f"[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:{resume_port}",
                        args.timeout_seconds)
        evidence["shipping_cold_resume_verified"] = True
        supervisor.stop(resumed, expected_exit=0, timeout_seconds=120)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print("PASS: seeded starter victory held its sector for peaceful movement, then a confirmed shared return "
              "checkpointed and resumed cold on the shipping host.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed peaceful sector failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "peaceful-sector-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
