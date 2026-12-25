#!/usr/bin/env python3
"""Installed pictures of stock's team panel and merc panel: the co-op client's beside the
single-player game's, for the same squad in the same battle.

Two clients join the starter battle; at the players' turn client A shows the team panel and
then the panel of its selected merc, and the game itself makes a screenshot of each. The
server saves the battle and stops. The ordinary single-player game (installed_single_player)
loads that very save and makes the same two screenshots. This program cuts the panel area
out of all four, puts each pair in one picture (client above, single player below, the
places that differ marked red in a third strip) and counts the pixels that differ.
The radar is left out of the count: the client draws it from the server's news.

Look at team.png and merc.png in the run's folder; the number only says where to look.
"""
import argparse
import json
from pathlib import Path
import re
import shutil
import struct
import time
import zlib

from full_engine_coop_installed_attach import select_merc
from full_engine_coop_installed_battle_resume import (
    RUN_ROOT_SOURCES, prepare_run, start_new_battle, stop_and_save_battle, wait_for_player_turn)
from full_engine_coop_installed_campaign import checkpoint_record
from full_engine_coop_installed_map_travel import set_resolution
from full_engine_coop_installed_npc_dialogue import wait_inventory_ui
from full_engine_coop_installed_process_smoke import (
    ProcessSupervisor, SmokeFailure, log_text, make_run_root, process_environment)

ROOT = Path(__file__).resolve().parents[1]
TAKEN = re.compile(r"^\[single player\] +\d+ s  picture (team|merc): top (\d+) size (\d+)x(\d+) "
                   r"radar (\d+),(\d+),(\d+),(\d+)$", re.MULTILINE)
TOLERANCE = 24  # of 255 in one colour: the same picture blitted twice is equal, a fading light is not


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--single-player-executable", type=Path, default=ROOT / "build/installed_single_player")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=600)
    parser.add_argument("--resolution", type=int, default=None,
                        help="SCREEN_RESOLUTION of both games (Ja2/local.h ids, e.g. 0 640x480, 5 1024x768); "
                             "the installation's own when left out")
    parser.add_argument("--allowed-share", type=float, default=0.05,
                        help="fail when more than this part of a panel differs")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 1800:
        parser.error("timeout must be 1..1800 seconds")
    if not 0 <= args.allowed_share <= 1:
        parser.error("the allowed share is 0..1")
    return args


def read_png(path):
    """(width, height, rows of RGB bytes) of an 8-bit true-colour PNG without interlacing."""
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SmokeFailure(f"{path} is no PNG")
    at, header, packed = 8, None, b""
    while at < len(data):
        length, kind = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + length]
        at += 12 + length
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            packed += body
    if header is None or header[2] != 8 or header[3] not in (2, 6) or header[6] != 0:
        raise SmokeFailure(f"{path} is a kind of PNG this program does not read: {header}")
    width, height, step = header[0], header[1], 3 if header[3] == 2 else 4
    raw, stride, rows = zlib.decompress(packed), width * step, []
    if len(raw) != height * (stride + 1):
        raise SmokeFailure(f"{path} is cut short")
    above = bytearray(stride)
    for line in range(height):
        start = line * (stride + 1)
        way, row = raw[start], bytearray(raw[start + 1:start + 1 + stride])
        if way > 4:
            raise SmokeFailure(f"{path} has an unknown filter {way}")
        for index in range(stride if way else 0):
            left = row[index - step] if index >= step else 0
            up = above[index]
            if way == 1:
                guess = left
            elif way == 2:
                guess = up
            elif way == 3:
                guess = (left + up) // 2
            else:
                corner = above[index - step] if index >= step else 0
                whole = left + up - corner
                near_left, near_up, near_corner = abs(whole - left), abs(whole - up), abs(whole - corner)
                guess = (left if near_left <= near_up and near_left <= near_corner else
                         up if near_up <= near_corner else corner)
            row[index] = (row[index] + guess) & 255
        above = row
        rows.append(bytes(row) if step == 3 else
                    b"".join(bytes(row[index:index + 3]) for index in range(0, stride, 4)))
    return width, height, rows


def write_png(path, width, rows):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, len(rows), 8, 2, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(b"".join(b"\x00" + row for row in rows))) + chunk(b"IEND", b""))


def compare(client, single, top, radar):
    """(share of the panel that differs, the panel with those places red). Both pictures are
    (width, height, rows); `radar` is left, top, width, height on the screen."""
    width, height, mine = client
    if (width, height) != single[:2]:
        raise SmokeFailure(f"the two games have another screen: {client[:2]} {single[:2]}")
    counted, wrong, marked = 0, 0, []
    for y in range(top, height):
        row = bytearray()
        for x in range(width):
            a, b = mine[y][x * 3:x * 3 + 3], single[2][y][x * 3:x * 3 + 3]
            if radar[0] <= x < radar[0] + radar[2] and radar[1] <= y < radar[1] + radar[3]:
                row += b"\x00\x00\x40"
                continue
            counted += 1
            if a != b and max(abs(p - q) for p, q in zip(a, b)) > TOLERANCE:
                wrong += 1
                row += b"\xff\x00\x00"
            else:
                row += bytes(value // 3 for value in a)
        marked.append(bytes(row))
    return (wrong / counted if counted else 1.0), marked


def beside(client, single, top, marked):
    """The rows of one picture: the client's panel, single player's, and where they differ."""
    line = [b"\xff\xff\xff" * client[0]] * 2
    return client[2][top:] + line + single[2][top:] + line + marked


def taken(log):
    """What the single-player game said of its pictures: {name: {top, size, radar}}."""
    found = {match[0]: {"top": int(match[1]), "size": [int(match[2]), int(match[3])],
                        "radar": [int(value) for value in match[4:8]]} for match in TAKEN.findall(log)}
    if set(found) != {"team", "merc"}:
        raise SmokeFailure(f"the single-player game made only these pictures: {sorted(found)}")
    return found


def screenshots(root):
    return sorted((root / "Screenshots").glob("SCREEN*.png"))


def stock_panel(probe, guard, deadline, merc):
    """Waits until stock's team panel (or merc panel) is up and has opened its faces."""
    last = None
    while time.monotonic() < deadline:
        last = probe.receive(probe.send("STOCK_PANEL"), ("stock_panel", "error"), deadline, guard)
        if last.get("kind") != "stock_panel":
            raise SmokeFailure(f"the client refused STOCK_PANEL: {last}")
        if last["shown"] and last["merc"] == merc:
            time.sleep(3)
            return last
        time.sleep(0.2)
    raise SmokeFailure(f"stock's {'merc' if merc else 'team'} panel never came up on the client: {last}")


def client_picture(probe, guard, deadline, root):
    before = screenshots(root)
    reply = probe.receive(probe.send("SCREENSHOT"), ("screenshot", "error"), deadline, guard)
    if reply.get("kind") != "screenshot":
        raise SmokeFailure(f"the client refused SCREENSHOT: {reply}")
    while time.monotonic() < deadline:
        new = [path for path in screenshots(root) if path not in before]
        if new:
            time.sleep(1)  # the file is written in one go, but not in no time
            return new[0]
        time.sleep(0.2)
    raise SmokeFailure("the client made no screenshot")


def single_player_pictures(supervisor, executable, run, save, merc, resolution, timeout):
    """The same two panels out of the ordinary game, which loads the server's save."""
    game_root = run / "single-player"
    make_run_root(game_root, *RUN_ROOT_SOURCES[str(run)])
    if resolution is not None:
        set_resolution(game_root / RUN_ROOT_SOURCES[str(run)][0].name, resolution)
    saves = game_root / "Profiles/UserProfile_JA2113/SavedGames"
    for folder in (saves, game_root / "home"):
        folder.mkdir(parents=True)
    shutil.copyfile(save, saves / "QuickSave.sav")
    game = supervisor.start("single-player", [str(executable)], game_root,
                            {**process_environment(), "HOME": str(game_root / "home"),
                             "JA2_SINGLE_PLAYER_PANELS": str(merc)})
    until = time.monotonic() + timeout
    while game.process.poll() is None and time.monotonic() < until:
        time.sleep(0.5)
    if game.process.poll() != 0:
        raise SmokeFailure(f"the single-player game did not end well: {game.process.poll()}")
    said, files = taken(log_text(game)), screenshots(game_root)
    if len(files) != 2:
        raise SmokeFailure(f"the single-player game made {len(files)} screenshots, not two")
    return said, dict(zip(("team", "merc"), files))


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe, single_exe = (path.resolve(strict=True) for path in (
        args.fixture_executable, args.client_executable, args.single_player_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the panel pictures need the test-only host")
    run = prepare_run(args.installed_data_root.resolve(strict=True), "ja2-coop-stock-panels-",
                      ("server", "client-a", "client-b"))
    print(f"Installed stock-panel logs and pictures: {run}", flush=True)
    evidence = {"qualification_scope": "starter_battle_stock_panel_pictures", "seeded_native_fixture": False,
                "physical_input_verified": False, "paint_verified": True, "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    for name in ("JA2_COOP_ENTRY_TEST_MODE", "JA2_COOP_OLD_PANELS"):
        environment.pop(name, None)
    timeout = args.timeout_seconds
    try:
        if args.resolution is not None:
            for name in ("client-a", "client-b"):
                set_resolution(run / name / RUN_ROOT_SOURCES[str(run)][0].name, args.resolution)
        server, clients, states = start_new_battle(supervisor, fixture, client_exe, run, environment, timeout)
        probes, guard, states = wait_for_player_turn(clients, server, timeout)
        deadline = time.monotonic() + timeout
        probe, merc = probes[0], tuple(states[0]["assigned"][0])
        select_merc(probe, guard, merc, len(states[0]["assigned"]), timeout)
        panels = {"team": stock_panel(probe, guard, deadline, False)}
        files = {"team": client_picture(probe, guard, deadline, run / "client-a")}
        closed = wait_inventory_ui(probe, guard, lambda ui: not ui["open"] and ui["outstanding"] == 0 and
                                   tuple(ui["actor"]) == merc, timeout, "the merc's closed panel")
        reply = probe.receive(probe.send("INVENTORY_INPUT", 1, *merc, 0xFFFF, closed["inventory_revision"]),
                              ("inventory_input", "error"), deadline, guard)
        if not reply.get("queued"):
            raise SmokeFailure(f"the key for the merc panel was not queued: {reply}")
        panels["merc"] = stock_panel(probe, guard, deadline, True)
        files["merc"] = client_picture(probe, guard, deadline, run / "client-a")
        evidence["client"] = {name: {**panels[name], "file": str(files[name])} for name in files}
        evidence["checkpoint"] = stop_and_save_battle(supervisor, server, clients, run)
        save = Path(checkpoint_record(run / "server-state")["save_path"])
        said, single = single_player_pictures(supervisor, single_exe, run, save, merc[0], args.resolution, timeout)
        evidence["single_player"] = {name: {**said[name], "file": str(single[name])} for name in single}
        for name in ("team", "merc"):
            for field in ("top", "size", "radar"):
                if panels[name][field] != said[name][field]:
                    raise SmokeFailure(f"the {name} panel's {field} is {panels[name][field]} on the client and "
                                       f"{said[name][field]} in the game")
            mine, theirs = read_png(files[name]), read_png(single[name])
            share, marked = compare(mine, theirs, said[name]["top"], said[name]["radar"])
            write_png(run / f"{name}.png", mine[0], beside(mine, theirs, said[name]["top"], marked))
            evidence.setdefault("different_share", {})[name] = round(share, 5)
        print(f"Pictures: {run / 'team.png'} and {run / 'merc.png'}", flush=True)
        too_much = {name: share for name, share in evidence["different_share"].items() if share > args.allowed_share}
        if too_much:
            raise SmokeFailure(f"more than {args.allowed_share:.0%} of a panel differs: {too_much}")
        evidence["passed"] = True
        print(f"PASS: the client's panels are single player's: {evidence['different_share']} of them differs.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed stock panels failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "stock-panels-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
