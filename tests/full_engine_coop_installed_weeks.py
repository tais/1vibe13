#!/usr/bin/env python3
"""Installed weeks: a campaign that holds most of the country goes on for weeks.

Two clients win the starter battle (seeded). The test host then makes every town but Tixa, Orta and Meduna the
players', with the SAM sites at D15, I8 and D2, through stock's own change of control, puts --militia militia in each
of those sectors and starts the creature quest. From then on everything is stock's: the queen answers, creatures come
out of their mine at night, mines pay, contracts end and scenes come due. The players let the clock run --days days
and answer what they are asked (soak_leg): a battle of the squad is entered and won (seeded), a notice clicked away, a
scene skipped, a contract renewed. Whatever holds the campaign up fails by name, and so does a server that cannot
stop with a clean save afterwards. Queued Screen input, not physical OS input or pixels.
"""
import argparse
import json
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_drassen_leg import soak_leg
from full_engine_coop_installed_lamps import pass_scenes
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)
from full_engine_coop_installed_sectors import arrange, on_the_map
from full_engine_coop_installed_tour import TourLeg

ROOT = Path(__file__).resolve().parents[1]
COUNTRY = re.compile(r"\[co-op entry test\] scenario (\d+): country sectors=(\d+) refused=(\d+) militia=(\d+) lair=(\d+)")
# What the server says about the country while the clock runs.
COUNTED = {
    "creatures beaten off": re.compile(r"\[dedicated\] creatures beaten off: "),
    "attacks on militia": re.compile(r"\[dedicated\] militia battle autoresolved: "),
    "of those lost": re.compile(r"\[dedicated\] militia battle autoresolved: .*outcome=defeated"),
    "attacks on civilians": re.compile(r"\[dedicated\] native prompt answered OK \(map notice\): Creatures attack and kill"),
}


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    parser.add_argument("--days", type=int, default=21)
    parser.add_argument("--militia", type=int, default=12, help="regular militia in each sector (0..20)")
    parser.add_argument("--budget-seconds", type=float, default=7200, help="real time for all the days")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if not 1 <= args.days <= 90 or not 0 <= args.militia <= 20:
        parser.error("1..90 days with 0..20 militia in a sector")
    if not 60 <= args.budget_seconds <= 14400:
        parser.error("the budget must be 60..14400 seconds")
    return args


def counts(log):
    return {name: len(line.findall(log)) for name, line in COUNTED.items()}


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the weeks probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-weeks-"))
    print(f"Installed weeks logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    evidence = {"qualification_scope": "weeks_with_most_of_the_country_held", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout, server = args.timeout_seconds, None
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
        leg.doctor = True
        leg.win_here()
        on_the_map(leg, lambda value: True)
        pass_scenes(leg)
        arrange(leg, f"country {args.militia}")
        deadline = time.monotonic() + timeout
        while not (country := COUNTRY.search(log_text(server))):
            leg.guard()
            if time.monotonic() > deadline:
                raise SmokeFailure("the test host never handed the country over")
            time.sleep(0.1)
        evidence["country"] = dict(zip(("sectors", "refused", "militia", "lair"), map(int, country.groups()[1:])))
        if evidence["country"]["lair"] < 1:
            raise SmokeFailure(f"no creatures settled: {evidence['country']}")
        print(f"The players hold {evidence['country']['sectors']} sectors; the clock runs {args.days} days.", flush=True)
        soak_leg(leg, args.budget_seconds, args.days)
        evidence["counts"] = counts(log_text(server))
        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=150)
        evidence["passed"] = True
        soak = evidence["soak"]
        print(f"PASS: {args.days} days went by with {evidence['country']['sectors']} sectors held: "
              f"{', '.join(f'{count} {name}' for name, count in evidence['counts'].items())}; {len(soak['battles'])} battle(s) "
              f"of the squad, {len(soak['notices'])} notice(s), {len(soak['scenes'])} scene(s), {len(soak['contracts'])} contract "
              f"round(s); the server stopped with a clean save.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        if server is not None:
            evidence["counts"] = counts(log_text(server))
            evidence["server_said"] = log_text(server).splitlines()[-40:]
        print(f"Installed weeks failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "weeks-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
