#!/usr/bin/env python3
"""Installed: two players take the stairs to levels with enemies, down to the queen's bunker.

Two clients win the starter battle (seeded) and go back to the map. The test host
puts the squad in one sector after the other (stock's own teleport, as in the sector
probe) and one merc on the stairs there; a player clicks the stairs and stock's
"Exiting Sector" menu. Required:

1. Tixa (J9), won on the surface (seeded): the stairs lead into the dungeon's
   garrison. Both clients show the battle below, which is won (seeded), and the
   squad comes up by the stairs again.
2. Orta (K4): the same into the cellars; the players return to the map from below.
3. The palace (P3): the queen leaves by the stairs, as her own turn does it. The
   squad follows her into the bunker, wins there (seeded) and a merc kills her. Both
   clients show that the campaign is won, and the server saves and stops.

The test host leaves at most six soldiers on each level, so the squad lives to see
the next stairs.

--sectors for a shorter list. With --resume-below the server is stopped in the battle
below the first one instead and started again: both players are back in that battle,
see everybody where they were, and one of their moves is applied. With --lose-below the
whole squad dies in that battle: a player answers the defeat box on the map, the other
one hires a merc, who lands. With --fight-below (Tixa and Orta) the two players fight the
battle below out themselves, with the sector probe's tough squad, instead of seeding the
win; the surface is still won seeded. Nothing is painted.
"""
import argparse
import json
from pathlib import Path
import re
import time

from full_engine_coop_installed_after_defeat import answer_defeat, close_laptop, hire_squad, landed
from full_engine_coop_installed_battle_resume import (
    apply_one_move, battle_view, prepare_run, resume_battle, stop_and_save_battle,
)
from full_engine_coop_installed_campaign_complete import wait_complete
from full_engine_coop_installed_contracts import press_run, skip_scene
from full_engine_coop_installed_defensive_entry import ASSIGNMENT_DEAD
from full_engine_coop_installed_drassen_leg import BATTLE_DECISION, CHECKPOINT_MARKER, STRATEGIC
from full_engine_coop_installed_exit_grid import (
    actor_of, click_exit, seed_victory, tactical_counts, wait_count, wait_tactical, world_exit_blocks,
)
from full_engine_coop_installed_hiring import wait_snapshot
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors, return_from_secured_sector
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, log_text, process_environment, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_sectors import arrange, arrive, name_of, on_the_map
from full_engine_coop_installed_tour import TourLeg, sector

ROOT = Path(__file__).resolve().parents[1]
SECTORS = "J9 K4 P3"
PALACE, QUEEN = [3, 16], 75
GARRISON = 6
SCENARIO = re.compile(r"\[co-op entry test\] scenario (\d+): (.*)")


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=120, help="for one step")
    parser.add_argument("--sectors", default=SECTORS, help="which of J9, K4 and P3, in order; P3 ends the campaign")
    below = parser.add_mutually_exclusive_group()
    below.add_argument("--resume-below", action="store_true", help="stop and resume the server in the first battle below")
    below.add_argument("--lose-below", action="store_true", help="the squad dies in the first battle below")
    below.add_argument("--fight-below", action="store_true", help="fight the battles below instead of seeding the win")
    parser.add_argument("--battle-seconds", type=float, default=1800, help="for one battle fought out below")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if not 60 <= args.battle_seconds <= 14400:
        parser.error("battle time must be 60..14400 seconds")
    names = args.sectors.split()
    if not names or any(name not in SECTORS.split() for name in names) or "P3" in names[:-1]:
        parser.error(f"choose from {SECTORS}, the palace last")
    if args.fight_below and "P3" in names:
        parser.error("--fight-below is for J9 and K4: the queen's bunker ends with her death, not a secured sector")
    args.sectors = [sector(name) for name in names]
    return args


def stairs_to(server, here, below):
    """The tiles of the loaded sector `here` from which stairs lead to `below`, as the server last listed them."""
    blocks = world_exit_blocks(server, here)
    return [source for source, destination, _ in (blocks[-1] if blocks else []) if list(destination) == list(below)]


class StairsLeg(TourLeg):
    """A tour leg whose test host arranges what would take an hour of walking."""
    scenarios = 0
    fight_below = False

    def scenario(self, what):
        """Asks for `what` and returns what the test host says about it."""
        self.scenarios += 1
        arrange(self, what)
        deadline = time.monotonic() + self.timeout
        while time.monotonic() < deadline:
            self.guard()
            for match in SCENARIO.finditer(log_text(self.server)):
                if int(match[1]) == self.scenarios:
                    return match[2]
            time.sleep(0.1)
        raise SmokeFailure(f"the test host never arranged: {what}")

    def win_and_stay(self):
        """Wins the loaded battle (seeded); the sector stays loaded for peaceful play."""
        previous = max(_secured_marker_sectors(self.server), default=0)
        enemies = sum(actor["team"] != 0 for actor in self.settled()[0]["actors"])
        self.win_every_wave(previous)
        self.settled()
        return enemies

    def fight_and_stay(self):
        """The two players win the loaded battle by fighting; the sector stays loaded for peaceful play."""
        enemies = sum(actor["team"] != 0 for actor in self.settled()[0]["actors"])
        self.fight_here()
        self.settled()
        return enemies

    def back_to_the_map(self):
        previous = max(_secured_marker_sectors(self.server)) - 1
        return_from_secured_sector(self.probes, self.guard, self.server, self.timeout, hold_seconds=1.0, previous=previous)
        self.world_changed()

    def world_changed(self):
        self.checkpoints += 1
        self.planned += 1
        wait_count(self.server, CHECKPOINT_MARKER, self.checkpoints, self.timeout)
        self.readmit()

    def take_stairs(self, here, below, kind):
        """A player's click on the stairs from `here` to `below`, with one merc already on them."""
        from full_engine_coop_installed_contracts import skip_scene
        from full_engine_coop_installed_npc_dialogue import conversations
        # A won battle starts stock's scenes (the first one's comes a few minutes after it): a player skips a
        # scene that is up before going on, as its box holds the sector's orders.
        if skip_scene(self.probes, self.guard, self.timeout, self.evidence):
            print("A scene came up in the won sector; a player skipped it there.", flush=True)
        tiles = stairs_to(self.server, here, below)
        if not tiles:
            raise SmokeFailure(f"no stairs lead from {here} to {below}")
        deadline = time.monotonic() + self.timeout
        chosen = conversations(self.probes[:1], self.guard, deadline)[0]["selected"]
        said = self.scenario(f"stand {tiles[0]} {chosen[0]}")
        if not said.endswith("done=1"):
            raise SmokeFailure(f"the merc could not be put on the stairs: {said}")
        while not all((actor_of(state, chosen) or {}).get("grid") == tiles[0]
                      for state in _states(self.probes, deadline, self.guard)):
            if time.monotonic() > deadline:
                raise SmokeFailure(f"the clients never showed the merc on the stairs at {tiles[0]}")
            time.sleep(0.1)
        accepted = f"[dedicated] exit-grid traversal accepted to ({below[0]},{below[1]},{below[2]})"
        entered = f"[dedicated] {kind} sector entered ({below[0]},{below[1]},{below[2]})"
        before = {marker: log_text(self.server).count(marker) for marker in (accepted, entered)}
        counts = tactical_counts(self.server, self.clients)
        click_exit(self.probes[0], self.guard, time.monotonic() + self.timeout, tiles[0],
                   lambda: log_text(self.server).count(accepted) > before[accepted])
        wait_count(self.server, accepted, before[accepted] + 1, self.timeout)
        wait_count(self.server, entered, before[entered] + 1, self.timeout)
        wait_tactical(self.server, self.clients, counts, self.timeout)
        self.world_changed()
        return tiles[0]


def stop_and_resume_below(leg, below, supervisor, fixture, client_exe, environment):
    """Stops the server in the battle below, starts it again and lets a player move. Returns the evidence."""
    saved = battle_view(leg.settled()[0])
    record = {"saved": saved, "checkpoint": stop_and_save_battle(supervisor, leg.server, leg.clients, leg.run)}
    leg.server, leg.clients, leg.probes, leg.guard, states, record["restored"] = resume_battle(
        supervisor, fixture, client_exe, leg.run, environment, leg.timeout, "server-resumed", saved)
    if not re.search(rf"world=\d+ sector={below[0]},{below[1]},{below[2]} ", log_text(leg.server)):
        raise SmokeFailure(f"the resumed battle is not in {below}")
    record["moved"] = apply_one_move(leg.probes, leg.guard, states, leg.timeout)
    if not record["moved"]:
        raise SmokeFailure("no move was applied in the restored battle")
    return record


def lose_below(leg, below):
    """The squad dies in the battle below, and the campaign goes on with a new merc. Returns the evidence."""
    leg.sequence += 1
    record = {"defeat": seed_victory(leg.run / "server", leg.settled(), leg.sequence, "starter-defeat")}
    answer_defeat(leg, below)
    leg.world_changed()
    ready = lambda shown: shown["campaign"][0]["phase"] == STRATEGIC and shown["economy"][0]["available"]
    roster = wait_snapshot(leg.probes, leg.guard, leg.timeout, ready, leg.evidence)["economy"][0]["roster"]
    if any(row["assignment"] != ASSIGNMENT_DEAD for row in roster):
        raise SmokeFailure(f"somebody survived the defeat in {below}: {roster}")
    player, steps = 1, record.setdefault("laptop", [])
    hired = [receipt["actor"] for receipt in hire_squad(leg, player, 1, steps)]
    close_laptop(leg, player, steps)
    deadline, last_time = time.monotonic() + leg.timeout, 0
    while time.monotonic() < deadline:
        if skip_scene(leg.probes, leg.guard, leg.timeout, leg.evidence):
            last_time = 0
            continue
        shown = wait_snapshot(leg.probes, leg.guard, leg.timeout, ready, leg.evidence)
        campaign = shown["campaign"][0]
        record["landed"] = landed(shown["economy"][0], hired)
        if record["landed"]:
            return record
        if campaign["arrival"]["decision"]:
            raise SmokeFailure(f"a decision came before the new merc landed: {campaign['arrival']}")
        if not campaign["compression_active"]:
            leader = next(index for index, value in enumerate(shown["campaign"]) if value["local_leader"])
            last_time = press_run(leg.probes[leader], leg.guard, last_time, leg.evidence)
        time.sleep(0.5)
    raise SmokeFailure("the new merc never landed")


def visit(leg, where, take_over_below=None):
    """One sector and the level below it. Returns what happened there. `take_over_below` takes over in the battle below."""
    leg.scenarios += 1
    seen = arrive(leg, where, leg.scenarios, GARRISON)
    surface, below = where + [0], where + [1]
    if seen["decision"]:
        snapshot = on_the_map(leg, lambda value: value["campaign"][0]["arrival"]["stage"] == 2)
        arrival = snapshot["campaign"][0]["arrival"]
        if arrival["kind"] != BATTLE_DECISION:
            raise SmokeFailure(f"an arrival decision the probe does not take: {arrival}")
        leg.enter_battle(arrival, 1)
        if where == PALACE:
            leg.settled()
            seen["queen"] = leg.scenario("queen-flees")
            if "here=1 level=1" not in seen["queen"]:
                raise SmokeFailure(f"the queen did not leave by the stairs: {seen['queen']}")
        seen["won_above"] = leg.win_and_stay()
    else:
        raise SmokeFailure(f"{name_of(where)} has no garrison to beat first: {seen}")
    seen["stairs"] = leg.take_stairs(surface, below, "hostile")
    if take_over_below:
        seen["below"] = take_over_below(below)
        return seen
    seen["won_below"] = leg.fight_and_stay() if leg.fight_below else leg.win_and_stay()
    if where == PALACE:
        seen["killed"] = leg.scenario(f"kill {QUEEN}")
        if "here=1" not in seen["killed"]:
            raise SmokeFailure(f"the queen was not in her bunker: {seen['killed']}")
        wait_complete(leg.probes, leg.guard, leg.timeout)
        seen["campaign_won"] = True
        return seen
    if where == sector("J9"):
        seen["stairs_up"] = leg.take_stairs(below, surface, "peaceful")
        leg.settled()
    leg.back_to_the_map()
    return seen


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the stairs probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    run = prepare_run(installed, "ja2-coop-stairs-", ("server", "server-resumed", "client-a", "client-b"))
    print(f"Installed stairs logs: {run}", flush=True)
    evidence = {"qualification_scope": "seeded_victories_stairs_into_enemies", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False, "sectors": {}}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       **({"JA2_COOP_ENTRY_TOUGH": "1"} if args.fight_below else {})))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}",
                        args.timeout_seconds)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], args.timeout_seconds)
        leg = StairsLeg(server, clients, run, args.timeout_seconds, evidence)
        leg.fight_below, leg.battle_seconds = args.fight_below, args.battle_seconds
        if args.fight_below:
            evidence["qualification_scope"] = "stairs_into_enemies_fought_below"
        evidence["starter"] = leg.win_here()
        if args.resume_below:
            where = args.sectors[0]
            evidence["under_way_to"] = name_of(where)
            seen = evidence["sectors"][name_of(where)] = visit(leg, where, lambda below: stop_and_resume_below(
                leg, below, supervisor, fixture, client_exe, environment))
            for client in leg.clients:
                supervisor.stop(client, expected_exit=0, timeout_seconds=30)
            evidence["passed"] = True
            print(f"PASS: the battle below {name_of(where)} was saved and resumed as it was, and a move was applied: "
                  f"{json.dumps(seen['below']['moved'])}.", flush=True)
            return 0
        if args.lose_below:
            args.sectors, where = [], args.sectors[0]
            evidence["under_way_to"] = name_of(where)
            evidence["sectors"][name_of(where)] = visit(leg, where, lambda below: lose_below(leg, below))
        for where in args.sectors:
            evidence["under_way_to"] = name_of(where)
            seen = evidence["sectors"][name_of(where)] = visit(leg, where)
            print(f"{name_of(where)}: won above and below; {json.dumps(seen)}", flush=True)
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["passed"] = True
        if args.lose_below:
            print(f"PASS: the squad died below {name_of(where)}, the players were told, a new merc landed, and the server "
                  f"stopped with a clean checkpoint.", flush=True)
            return 0
        print(f"PASS: the squad took the stairs into the enemies below {', '.join(evidence['sectors'])}"
              f"{', killed the queen in her bunker and won the campaign' if PALACE in args.sectors else ''}, "
              f"and the server stopped with a clean checkpoint.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed stairs probe failed at {evidence.get('under_way_to', 'the starter battle')}: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "stairs-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
