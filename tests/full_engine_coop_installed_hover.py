#!/usr/bin/env python3
"""Installed hover: the name and life of the actor under the mouse.

Two clients win the starter battle (seeded) and A9 stays loaded for peaceful
play. On each client the mouse is placed over one of the team's mercs, where
that client itself says the merc's body is drawn: its tactical view labels the
merc with its name and its life as the replicated state has it, the way stock
labels the soldier under the cursor. Over the TEAM panel no actor is labelled.
Set mouse positions and the label the Screen drew, not painted pixels.
"""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_cursor import cursor_reply, mouse_at
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_movement import _Probe, _actor, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]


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


def text(units):
    return "".join(chr(unit) for unit in units)


def hover(probe, guard, deadline):
    reply = probe.receive(probe.send("HOVER"), ("hover", "error"), deadline, guard)
    if reply.get("kind") != "hover":
        raise SmokeFailure(f"the client did not report its hover label: {reply}")
    return reply


def actor_screen(probe, guard, deadline, actor):
    reply = probe.receive(probe.send("ACTOR_SCREEN", *actor), ("actor_screen", "error"), deadline, guard)
    if reply.get("kind") != "actor_screen":
        raise SmokeFailure(f"the client did not report where {actor} is drawn: {reply}")
    return reply if reply.get("found") else None


def centre(box):
    return ((box[0] + box[2]) // 2, (box[1] + box[3]) // 2)


def inside(point, box):
    return box[0] <= point[0] < box[2] and box[1] <= point[1] < box[3]


def pick_target(boxes, width, viewport_bottom):
    """A merc whose body centre is on the map view and in no other merc's
    body, so the label cannot belong to a neighbour. None if there is none."""
    for actor, box in boxes.items():
        point = centre(box)
        if not (0 <= point[0] < width and 0 <= point[1] < viewport_bottom):
            continue
        if any(inside(point, other) for key, other in boxes.items() if key != actor):
            continue
        return actor
    return None


def wait_label(probe, guard, deadline, wanted, within=15):
    """Polls until the drawn label is `wanted` (an actor) or, with None, until
    no actor is labelled; returns the last reply."""
    until = min(deadline, time.monotonic() + within)
    reply = {}
    while time.monotonic() < until:
        reply = hover(probe, guard, deadline)
        labelled = tuple(reply["actor"]) if reply.get("ready") and reply.get("actor") else None
        if reply.get("ready") and labelled == wanted:
            return reply
        time.sleep(0.1)
    raise SmokeFailure(f"the tactical view labelled {reply.get('actor')}, not {wanted}: {reply}")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("hover probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-hover-"))
    print(f"Installed hover logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "peaceful_sector_hover_name_and_life", "seeded_native_fixture": False,
                "physical_input_verified": False, "paint_verified": False, "passed": False, "clients": []}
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
        time.sleep(3)
        states = _states(probes, deadline, guard)
        team = [tuple(actor) for actor in states[0]["assigned"] + states[1]["assigned"]
                if _actor(states[0], tuple(actor))["life"] > 0]
        for index, probe in enumerate(probes):
            layout = cursor_reply(probe, guard, deadline)
            width, height = layout["screen"]
            boxes = {}
            for actor in team:
                drawn = actor_screen(probe, guard, deadline, actor)
                if drawn:
                    boxes[actor] = drawn
            target = pick_target({actor: drawn["box"] for actor, drawn in boxes.items()}, width,
                                 layout["viewport_bottom"])
            if not target:
                raise SmokeFailure(f"client {index} draws no merc clear of the others on the map view: {boxes}")
            point = centre(boxes[target]["box"])
            mouse_at(probe, guard, deadline, *point)
            label = wait_label(probe, guard, deadline, target)
            name = text(boxes[target]["name"])
            life = _actor(_states(probes, deadline, guard)[index], target)
            if text(label["name"]) != name or not name or label["life"] != life["life"] or label["hostile"]:
                raise SmokeFailure(f"client {index} labelled {target} as {text(label['name'])!r} life {label['life']}, "
                                   f"not {name!r} life {life['life']}")
            mouse_at(probe, guard, deadline, 100, (layout["viewport_bottom"] + height) // 2)
            wait_label(probe, guard, deadline, None)
            evidence["clients"].append({"target": list(target), "mouse": list(point), "name": name,
                                        "life": label["life"], "max": label["max"], "box": label["box"]})
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        shown = "; ".join(f"client {index}: {entry['name']} {entry['life']}/{entry['max']} at {entry['mouse']}"
                          for index, entry in enumerate(evidence["clients"]))
        print(f"PASS: each tactical view labelled the merc under the mouse with its name and life ({shown}); "
              f"over the TEAM panel nothing was labelled.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed hover failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "hover-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
