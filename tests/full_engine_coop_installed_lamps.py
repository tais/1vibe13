#!/usr/bin/env python3
"""Installed lamps: at night every tile is as bright for both players as it is on the server.

Two clients win the starter battle (seeded). The test host puts the squad in San Mona (C5),
where 65 lamps burn all night and 31 more in the evening; enemies there are beaten by day
(seeded). It turns the clock to just before nine in the evening, the players enter the town
again and stay until the lamps go on by themselves. Then a flare burns beside a merc. Client B is then killed and comes back. Before the lamps, after
them, with the flare and after the return, the land and the roof of every tile must have the
same shade on both clients as on the server, and the lamps must light a good part of the
town. Screenshots of a lamp before and after are kept for a person to look at. Until now
the clients drew no lamp at all: the town was as dark as a field.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_campaign import qualification_guard, wait_ui
from full_engine_coop_installed_contracts import skip_scene
from full_engine_coop_installed_drassen_leg import acknowledge_notice
from full_engine_coop_installed_exit_grid import tactical_counts, wait_tactical
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_rooms import screenshots
from full_engine_coop_installed_sectors import arrange, name_of, on_the_map, visit
from full_engine_coop_installed_tour import TourLeg, sector

ROOT = Path(__file__).resolve().parents[1]
CLOCK = re.compile(r"\[co-op entry test\] scenario (\d+): clock (\d+):(\d+)")
FLARE = re.compile(r"\[co-op entry test\] scenario (\d+): flare grid=(-?\d+) burns=([01])")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=240)
    parser.add_argument("--sector", default="C5", help="a sector with lamps that go on at nine")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    try:
        args.sector = sector(args.sector)
    except ValueError as error:
        parser.error(str(error))
    return args


def differences(server, client):
    """The tiles whose land or roof has another shade: [layer, tile, server's, client's]."""
    if server["columns"] != client["columns"] or any(len(server[layer]) != len(client[layer]) for layer in ("land", "roof")):
        return [["map", 0, str(server["columns"]), str(client["columns"])]]
    return [[layer, grid, ours, theirs] for layer in ("land", "roof")
            for grid, (ours, theirs) in enumerate(zip(server[layer], client[layer])) if ours != theirs]


def lit(shades):
    """The land tiles brighter than the sky alone makes them."""
    return [grid for grid, shade in enumerate(shades["land"]) if shade != "-" and int(shade, 16) < shades["ambient"]]


class Shades:
    """Asks the server and the clients how bright their worlds are."""

    def __init__(self, leg):
        self.leg = leg
        self.scenarios = 0

    def scenario(self, what):
        """One request to the test host; returns its number once it was taken up."""
        self.scenarios += 1
        arrange(self.leg, what)
        return self.scenarios

    def line(self, number, pattern):
        deadline = time.monotonic() + self.leg.timeout
        while time.monotonic() < deadline:
            self.leg.guard()
            for match in pattern.finditer(log_text(self.leg.server)):
                if int(match[1]) == number:
                    return match
            if not skip_scene(self.leg.probes, self.leg.guard, 60, self.leg.evidence) and not acknowledge_notice(self.leg):
                time.sleep(0.1)
        raise SmokeFailure(f"the test host never answered request {number}")

    def server(self):
        path = self.leg.run / "server" / f"shades-{self.scenario('shades')}.json"
        deadline = time.monotonic() + self.leg.timeout
        while not path.exists():
            self.leg.guard()
            if time.monotonic() > deadline:
                raise SmokeFailure("the server never wrote its shades")
            time.sleep(0.05)
        return json.loads(path.read_text(encoding="ascii"))

    def client(self, index):
        probe = self.leg.probes[index]
        reply = probe.receive(probe.send("SHADES"), "shades", time.monotonic() + self.leg.timeout, self.leg.guard)
        if not reply["ready"]:
            return None
        record = json.loads((self.leg.run / probe.managed.name.replace("-again", "") / "shades.json").read_text(encoding="ascii"))
        record["bound"] = reply["bound"]
        return record

    def same(self, what, wanted=lambda server: True, timeout=30):
        """The server's shades once `wanted` holds for them and both clients show the same."""
        deadline, last = time.monotonic() + timeout, None
        while time.monotonic() < deadline:
            server = self.server()
            if wanted(server):
                clients = [self.client(index) for index in range(len(self.leg.probes))]
                wrong = [["not ready"] if client is None else differences(server, client) for client in clients]
                last = {"lamps": server["lamps"], "ambient": server["ambient"], "clients": [
                    client and {key: client[key] for key in ("lamps", "ambient", "bound")} for client in clients],
                    "wrong": [len(tiles) for tiles in wrong], "tiles": [tiles[:12] for tiles in wrong]}
                if not any(wrong) and all(client["bound"] and client["lamps"] == server["lamps"] for client in clients):
                    print(f"{what}: {server['lamps']} lamps, {len(lit(server))} tiles lit, the same on both clients.", flush=True)
                    return server
            else:
                last = {"lamps": server["lamps"], "ambient": server["ambient"]}
            time.sleep(1)
        raise SmokeFailure(f"{what}: the clients' light is not the server's: {json.dumps(last)}")


def pass_scenes(leg, quiet=3):
    """The players skip every cutaway scene and answer every notice, until none has come for `quiet` seconds."""
    deadline, since = time.monotonic() + leg.timeout, time.monotonic()
    while time.monotonic() - since < quiet:
        leg.guard()
        if time.monotonic() > deadline:
            raise SmokeFailure("the scenes and notices on the map never ended")
        if skip_scene(leg.probes, leg.guard, 60, leg.evidence) or acknowledge_notice(leg):
            since = time.monotonic()
        time.sleep(0.2)


def enter(leg, where):
    """Stock's Tactical button takes both players into the quiet sector, and they stay there."""
    from full_engine_coop_installed_map_time import press_exit
    counts, deadline = tactical_counts(leg.server, leg.clients), time.monotonic() + leg.timeout
    wait_ui(leg.probes[1], deadline, leg.guard, lambda value: value["ready"] and value["enabled"] and
            value["decision"] == 0 and value["selected"] != [0, 0] and not value["action_pending"])
    press_exit(leg.probes[1], leg.guard, deadline, "tactical")
    wait_for_marker(leg.server, f"[dedicated] peaceful sector entered ({where[0]},{where[1]},0)", leg.timeout)
    wait_tactical(leg.server, leg.clients, counts, leg.timeout)
    leg.probes = [_Probe(client) for client in leg.clients]


def summary(shades):
    return {"lamps": shades["lamps"], "ambient": shades["ambient"], "lit": len(lit(shades))}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the lamp probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-lamps-"))
    print(f"Installed lamp logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "lamps_light_the_town", "seeded_native_fixture": True,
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
        leg = TourLeg(server, clients, run, timeout, evidence)
        shades = Shades(leg)
        evidence["by_day"] = summary(shades.same("A9 by day"))
        evidence["starter"] = leg.win_here()
        on_the_map(leg, lambda value: True)
        shades.scenarios += 1
        evidence["visit"] = visit(leg, args.sector, shades.scenarios)
        if not evidence["visit"]["exists"]:
            raise SmokeFailure(f"{name_of(args.sector)} has no map")
        on_the_map(leg, lambda value: True)
        pass_scenes(leg)
        # A scene that comes due on the way stops the clock there.
        for _ in range(12):
            clock = shades.line(shades.scenario("clock 20 58"), CLOCK)
            evidence.setdefault("clock", []).append(f"{clock[2]}:{clock[3]}")
            pass_scenes(leg)
            if evidence["clock"][-1] == "20:58":
                break
        else:
            raise SmokeFailure(f"it never got evening: {evidence['clock']}")
        enter(leg, args.sector)
        before = shades.same(f"{name_of(args.sector)} at dusk")
        evidence["dusk"] = summary(before)
        states = _states(leg.probes, time.monotonic() + timeout, leg.guard)
        merc = next(actor for actor in states[0]["actors"] if [actor["slot"], actor["inc"]] in states[0]["assigned"])
        screenshots(leg.probes, leg.guard, timeout, merc["grid"])
        lamps = shades.same("After nine", lambda value: value["lamps"] > before["lamps"], 400)
        evidence["night"] = summary(lamps)
        new = sorted(set(lit(lamps)) - set(lit(before)))
        evidence["newly_lit"] = len(new)
        if len(new) < 200:
            raise SmokeFailure(f"the lamps lit only {len(new)} more tiles")
        brightest = min(new, key=lambda grid: int(lamps["land"][grid], 16))
        screenshots(leg.probes, leg.guard, timeout, brightest)

        columns = lamps["columns"]
        dark = [grid for grid in range(merc["grid"] - 6 * columns - 6, merc["grid"] + 6 * columns + 7)
                if 0 <= grid < len(lamps["land"]) and lamps["land"][grid] != "-" and
                abs(grid % columns - merc["grid"] % columns) <= 6]
        spot = max(dark, key=lambda grid: int(lamps["land"][grid], 16))
        flare = shades.line(shades.scenario(f"flare {spot} 60 4"), FLARE)
        if flare[3] != "1":
            raise SmokeFailure(f"the flare did not burn: {flare[0]}")
        burning = shades.same("With a flare", lambda value: value["lamps"] == lamps["lamps"] + 1)
        evidence["flare"] = {**summary(burning), "grid": spot, "before": lamps["land"][spot], "after": burning["land"][spot]}
        if int(burning["land"][spot], 16) >= int(lamps["land"][spot], 16):
            raise SmokeFailure(f"the flare did not light its own tile: {evidence['flare']}")
        screenshots(leg.probes, leg.guard, timeout, spot)

        # Client B is gone and comes back with its own state folder.
        ProcessSupervisor._request_stop(clients[1], True)
        clients[1].process.wait(timeout=30)
        clients[1].close_log()
        returned = supervisor.start("client-b-again", client_command(client_exe, run / "client-b-state", port),
                                    run / "client-b", environment, driven=True)
        clients = leg.clients = [clients[0], returned]
        wait_for_markers([(returned, READY_MARKER), (returned, TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        leg.guard = qualification_guard(server, clients, planned_reconnects=leg.planned + 1)
        leg.probes = [_Probe(client) for client in clients]
        evidence["returned"] = summary(shades.same("After client B came back"))
        screenshots([leg.probes[1]], leg.guard, timeout, brightest)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        evidence["passed"] = True
        print(f"PASS: the lamps of {name_of(args.sector)} went on by themselves and lit {len(new)} tiles; with them, with a "
              f"flare and after a client came back, all {len(lamps['land'])} tiles were as bright on both clients as on the server.",
              flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed lamps failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "lamps-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
