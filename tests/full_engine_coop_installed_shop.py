#!/usr/bin/env python3
"""Installed shop: a merc trades with a dealer on stock's own screen, against the installed goods and prices.

Two clients win the starter battle (seeded) and stay in the quiet sector. The test host brings a dealer of the
campaign to client A's merc, so that nobody has to walk to San Mona. Then, all with the mouse and through the
client's own Screen:

1. Client A talks to the dealer and clicks the row Buy/Sell (or stock's word for this dealer): the talk panel
   closes and stock's shop opens on A only. Client B's click on the dealer opens nothing: the dealer is busy.
2. With a dealer who sells: A clicks the cheapest thing, then Transaction, then Yes. The price leaves the shared
   account, and after Done the merc carries the thing.
3. With a dealer who also buys: A sells it again, out of the merc's pocket.
4. A opens the shop once more, offers a thing, asks for one of the dealer's and is killed in the middle of the
   deal. The shop closes on the server; the merc, the account and the dealer have exactly what they had.
5. Client B opens the same shop with a merc of its own.

The test host counts what the merc, the account and the dealer have; nothing is read off the picture. A's first
screenshot of the shop is there to be looked at. Queued Screen input, not physical OS input.
"""
import argparse
import json
import os
from pathlib import Path
import re
import tempfile
import time

from full_engine_coop_installed_attach import select_merc
from full_engine_coop_installed_bayonet import messages
from full_engine_coop_installed_campaign import qualification_guard
from full_engine_coop_installed_cursor import click, mouse_at
from full_engine_coop_installed_exit_grid import seed_victory
from full_engine_coop_installed_hover import centre
from full_engine_coop_installed_movement import _Probe, _states
from full_engine_coop_installed_npc_dialogue import (
    GIVE_ROW, MAXIMUM_STALE_RETRIES, command_outcome, conversations, find_actor, last_command, screenshot, talk_click,
    wait_conversations)
from full_engine_coop_installed_peaceful_sector import _secured_marker_sectors
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
# Profile and stock's word in the talk panel (Arms Dealer Init.h, ubTypeOfArmsDealer).
DEALERS = {"franz": (124, "Buy/Sell"), "tony": (91, "Buy/Sell"), "jake": (113, "Buy/Sell"), "tina": (129, "Buy/Sell"),
           "gabby": (104, "Buy/Sell"), "keith": (147, "Buy/Sell"), "devin": (61, "Buy"), "howard": (125, "Buy"),
           "sam": (126, "Buy"), "frank": (92, "Buy"), "herve": (151, "Buy"), "micky": (96, "Sell"),
           "arnie": (128, "Repair"), "fredo": (130, "Repair"), "perko": (74, "Repair")}
DEALER_LINE = re.compile(r"^\[co-op entry test\] shop dealer: profile=(\d+) dealer=(\d+) actor=(\d+):(\d+) grid=(-?\d+)$", re.M)
COUNT_LINE = re.compile(r"^\[co-op entry test\] shop count: balance=(-?\d+) goods=(\d+) items=([\d:,]*)$", re.M)
CLOSED_LINE = re.compile(r"^\[dedicated\] shop (\d+) closed: (.*)$", re.M)


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--dealer", choices=sorted(DEALERS), default="franz")
    parser.add_argument("--timeout-seconds", type=float, default=300)
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    return args


def parse_dealer(text):
    """Who the test host brought, or None."""
    found = DEALER_LINE.findall(text)
    if not found:
        return None
    profile, dealer, slot, incarnation, grid = (int(value) for value in found[-1])
    return {"profile": profile, "dealer": dealer, "slot": slot, "inc": incarnation, "grid": grid}


def parse_counts(text):
    """All counts of the test host, oldest first."""
    counts = []
    for balance, goods, items in COUNT_LINE.findall(text):
        carried = dict(tuple(int(value) for value in item.split(":")) for item in items.split(",") if item)
        counts.append({"balance": int(balance), "goods": int(goods), "items": carried})
    return counts


def cheapest(goods, money):
    """What costs least of what the players can pay, or None."""
    payable = [thing for thing in goods if 0 < thing["price"] <= money]
    return min(payable, key=lambda thing: (thing["price"], thing["slot"])) if payable else None


def more_of(before, after, item):
    """How many more of an item the merc carries now."""
    return after["items"].get(item, 0) - before["items"].get(item, 0)


def ask_host(server_root, what, profile, merc):
    """One line for the test host, there in one go."""
    trigger = server_root / "shop-trigger.txt"
    written = server_root / "shop-trigger.new"
    written.write_text(f"{what} {profile} {merc[0]} {merc[1]}\n", encoding="utf-8")
    os.replace(written, trigger)


def count(server, server_root, profile, merc, timeout):
    known = len(parse_counts(log_text(server)))
    ask_host(server_root, "count", profile, merc)
    until = time.monotonic() + timeout
    while time.monotonic() < until:
        counts = parse_counts(log_text(server))
        if len(counts) > known:
            return counts[-1]
        time.sleep(0.1)
    raise SmokeFailure("the test host never counted what the merc has")


def shop_of(probe, guard, deadline):
    reply = probe.receive(probe.send("SHOP"), ("shop", "error"), deadline, guard)
    if reply.get("kind") != "shop":
        raise SmokeFailure(f"the client refused SHOP: {reply}")
    return reply


def wait_shop(probe, guard, predicate, timeout, what):
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        last = shop_of(probe, guard, deadline)
        if predicate(last):
            return last
        time.sleep(0.1)
    raise SmokeFailure(f"{probe.managed.name}: the shop never showed {what}; last={json.dumps(last)[:900]}")


def press(probe, guard, box, timeout):
    if not box:
        raise SmokeFailure("there is nothing to click")
    deadline = time.monotonic() + timeout
    point = centre(box)
    mouse_at(probe, guard, deadline, *point)
    time.sleep(0.2)
    click(probe, guard, deadline, *point, "LEFT")


def settled(shop):
    return shop["shown"] and not shop["waiting"] and not shop["asks"]


def open_shop(probe, guard, dealer, word, timeout):
    """The talk cursor on the dealer, then the row with stock's word for their trade."""
    for _ in range(MAXIMUM_STALE_RETRIES):
        previous = last_command(conversations([probe], guard, time.monotonic() + timeout)[0])
        talk_click(probe, guard, dealer, timeout)
        if command_outcome(probe, guard, previous, lambda r: r["conversation"] != 0, timeout) == "done":
            break
        time.sleep(0.5)
    else:
        raise SmokeFailure("talking to the dealer stayed stale")
    deadline = time.monotonic() + timeout
    panel = {}
    while time.monotonic() < deadline:
        record = conversations([probe], guard, deadline)[0]
        panel = record.get("panel") or {}
        if panel.get("shown") and panel["rows"][GIVE_ROW]["enabled"]:
            break
        # Some dealers open the shop by themselves once they have said hello.
        shop = shop_of(probe, guard, deadline)
        if shop["shown"]:
            return shop, None
        time.sleep(0.2)
    else:
        raise SmokeFailure(f"the talk panel never offered the trade: {panel}")
    row = panel["rows"][GIVE_ROW]
    if row["word"] != word:
        raise SmokeFailure(f"the row of this dealer says {row['word']}, stock says {word}")
    press(probe, guard, row["box"], timeout)
    return wait_shop(probe, guard, lambda shop: settled(shop) and shop["shop"] != 0, timeout, "stock's screen"), row["word"]


def leave_shop(probe, guard, timeout):
    press(probe, guard, wait_shop(probe, guard, settled, timeout, "a quiet table")["done"], timeout)
    wait_shop(probe, guard, lambda shop: not shop["shown"] and not shop["shop"], timeout, "the closed shop")


def others_stay_out(probes, guard, dealer, shop, timeout):
    """Client B sees no shop, and its click on the dealer opens no talk panel."""
    if shop_of(probes[1], guard, time.monotonic() + timeout)["shop"]:
        raise SmokeFailure("client B is in client A's shop")
    talk_click(probes[1], guard, dealer, timeout)
    time.sleep(3)
    talk = conversations(probes[1:], guard, time.monotonic() + timeout)[0]
    still = shop_of(probes[0], guard, time.monotonic() + timeout)
    if talk["conversation"] or not still["shown"] or still["shop"] != shop["shop"]:
        raise SmokeFailure(f"client B's click disturbed the shop: {talk}, {still}")
    said = messages(probes[1], guard, time.monotonic() + timeout)
    return {"client_b_ui_message": said.get("ui_message")}


def buy(probe, guard, shop, timeout):
    """The cheapest thing, paid from the account. Returns it as it lay with the dealer."""
    thing = cheapest(shop["goods"], shop["money"])
    if thing is None:
        raise SmokeFailure(f"the dealer has nothing the players can pay: {shop['money']}, {shop['goods']}")
    press(probe, guard, thing["box"], timeout)
    chosen = wait_shop(probe, guard, lambda now: settled(now) and any(
        offer["item"] == thing["item"] for offer in now["dealers_offer"]), timeout, "the thing in the dealer's offer")
    press(probe, guard, chosen["transaction"], timeout)
    asked = wait_shop(probe, guard, lambda now: now["asks"] and now.get("yes"), timeout, "the question for the money")
    press(probe, guard, asked["yes"], timeout)
    paid = wait_shop(probe, guard, lambda now: settled(now) and not now["dealers_offer"] and
                     now["money"] < shop["money"], timeout, "the thing paid")
    thing["paid"] = shop["money"] - paid["money"]
    return thing


def offer(probe, guard, shop, item, timeout):
    """One of the merc's things out of its pocket and onto the player's side of the table."""
    pocket = next((pocket for pocket in shop["pockets"] if pocket["item"] == item), None)
    if pocket is None:
        raise SmokeFailure(f"the merc's pockets show no item {item}: {shop['pockets']}")
    press(probe, guard, pocket["box"], timeout)
    held = wait_shop(probe, guard, lambda now: now["shown"] and not now["waiting"] and now["held"] == item, timeout,
                     "the thing in hand")
    press(probe, guard, held["offer_box"], timeout)
    return wait_shop(probe, guard, lambda now: settled(now) and not now["held"] and any(
        thing["item"] == item for thing in now["players_offer"]), timeout, "the thing in the player's offer")


def sell(probe, guard, shop, item, timeout):
    lies = offer(probe, guard, shop, item, timeout)
    press(probe, guard, lies["transaction"], timeout)
    return wait_shop(probe, guard, lambda now: settled(now) and not any(
        thing["item"] == item for thing in now["players_offer"]), timeout, "the thing sold")


def drop_out(supervisor, probe, guard, server, shop, timeout, evidence):
    """Client A dies with a thing of each side on the table."""
    if shop["pockets"]:
        shop = offer(probe, guard, shop, shop["pockets"][0]["item"], timeout)
        evidence["offered"] = shop["players_offer"]
    thing = cheapest(shop["goods"], shop["money"])
    if thing is not None and evidence["word"] in ("Buy/Sell", "Buy"):
        press(probe, guard, thing["box"], timeout)
        shop = wait_shop(probe, guard, lambda now: settled(now) and now["dealers_offer"], timeout, "both offers")
        evidence["asked_for"] = shop["dealers_offer"]
    if not evidence.get("offered") and not evidence.get("asked_for"):
        raise SmokeFailure("there is nothing on the table to lose")
    closed = len(CLOSED_LINE.findall(log_text(server)))
    supervisor._request_stop(probe.managed, True)
    until = time.monotonic() + timeout
    while time.monotonic() < until:
        lines = CLOSED_LINE.findall(log_text(server))
        if len(lines) > closed:
            evidence["closed_because"] = lines[-1][1]
            return
        time.sleep(0.2)
    raise SmokeFailure("the shop stayed open without its customer's player")


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the shop probe needs the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-shop-"))
    print(f"Installed shop logs and pictures: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
    profile, word = DEALERS[args.dealer]
    evidence = {"qualification_scope": "installed_shop", "seeded_native_fixture": True, "physical_input_verified": False,
                "paint_verified": False, "dealer": args.dealer, "word": word, "passed": False}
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
        until = time.monotonic() + timeout
        while not _secured_marker_sectors(server):
            if time.monotonic() > until:
                raise SmokeFailure("the seeded A9 victory never secured the sector")
            time.sleep(0.2)
        wait_conversations(probes, guard, lambda r: r[0]["conversation"] == 0, timeout, "no open conversation")

        mine = _states(probes, time.monotonic() + timeout, guard)[0]["assigned"]
        merc = tuple(mine[0])
        select_merc(probes[0], guard, merc, len(mine), timeout)
        ask_host(run / "server", "dealer", profile, merc)
        until, dealer = time.monotonic() + timeout, None
        while time.monotonic() < until and dealer is None:
            brought = parse_dealer(log_text(server))
            states = _states(probes, time.monotonic() + timeout, guard)
            seen = [brought and find_actor(state, lambda actor: actor["profile"] == profile and actor["life"] > 0)
                    for state in states]
            dealer = seen[0] if all(seen) else None
            time.sleep(0.2)
        if dealer is None:
            raise SmokeFailure("the clients never saw the dealer")
        evidence["brought"] = parse_dealer(log_text(server))

        # 1. The shop, and who is in it.
        begin = count(server, run / "server", profile, merc, timeout)
        shop, evidence["row"] = open_shop(probes[0], guard, dealer, word, timeout)
        if tuple(shop["customer"]) != merc or shop["money"] != begin["balance"]:
            raise SmokeFailure(f"the shop is not this merc's, or shows other money than {begin['balance']}: {shop}")
        time.sleep(2)  # the panel's faces open
        screenshot(probes[:1], guard, timeout)
        evidence["goods"] = [[thing["item"], thing["count"], thing["price"]] for thing in shop["goods"]]
        evidence["busy"] = others_stay_out(probes, guard, dealer, shop, timeout)

        # 2. and 3. Buying, and selling the same thing again.
        if word in ("Buy/Sell", "Buy"):
            thing = buy(probes[0], guard, shop, timeout)
            leave_shop(probes[0], guard, timeout)
            bought = count(server, run / "server", profile, merc, timeout)
            evidence["bought"] = {"thing": thing, "before": begin, "after": bought}
            if more_of(begin, bought, thing["item"]) < 1 or begin["balance"] - bought["balance"] != thing["paid"] or \
                    thing["paid"] != thing["price"]:
                raise SmokeFailure(f"the deal is not what the screen said: {evidence['bought']}")
            if word == "Buy/Sell":
                shop, _ = open_shop(probes[0], guard, dealer, word, timeout)
                sell(probes[0], guard, shop, thing["item"], timeout)
                leave_shop(probes[0], guard, timeout)
                sold = count(server, run / "server", profile, merc, timeout)
                evidence["sold"] = sold
                got = sold["balance"] > bought["balance"] or any(
                    more_of(bought, sold, item) > 0 for item in sold["items"])
                if more_of(bought, sold, thing["item"]) >= 0 or not got:
                    raise SmokeFailure(f"the thing was not sold for anything: {bought} -> {sold}")
        else:
            leave_shop(probes[0], guard, timeout)

        # 4. Client A dies in the middle of a deal.
        before = count(server, run / "server", profile, merc, timeout)
        shop, _ = open_shop(probes[0], guard, dealer, word, timeout)
        drop_out(supervisor, probes[0], guard, server, shop, timeout, evidence)
        guard = qualification_guard(server, clients[1:])
        after = count(server, run / "server", profile, merc, timeout)
        evidence["dropped_out"] = {"before": before, "after": after}
        if before != after:
            raise SmokeFailure(f"the deal nobody finished changed something: {before} -> {after}")

        # 5. The dealer has time for the other player.
        shop, _ = open_shop(probes[1], guard, dealer, word, timeout)
        evidence["client_b_customer"] = shop["customer"]
        leave_shop(probes[1], guard, timeout)
        evidence["passed"] = True
        print(f"PASS: {args.dealer}'s shop opened from the talk panel on client A only; "
              + (f"item {evidence['bought']['thing']['item']} was bought for ${evidence['bought']['thing']['paid']}"
                 + (" and sold again" if "sold" in evidence else "") + "; " if "bought" in evidence else "")
              + f"client A was killed in the middle of a deal and nothing was lost (closed: {evidence['closed_because']}); "
              "client B traded next. Look at client A's screenshot of the shop.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed shop failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "shop-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")
        if "server" in locals():
            lines = [line for line in log_text(server).splitlines() if "shop" in line or "runtime failed" in line]
            print("\n".join(lines[-20:]), flush=True)


if __name__ == "__main__":
    raise SystemExit(main())
