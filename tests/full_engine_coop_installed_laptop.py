#!/usr/bin/env python3
"""Installed laptop probe: stock's own laptop on the co-op client.

After the starter victory at A9 one player looks at the map over the won
sector (m) and opens stock's laptop there, while the other player stays in the
sector; the Tactical button then shows the sector again. Once everybody is back
on the map, the Laptop button opens it again.
1. Every page is opened: finances, personnel, history, files, mail and the
   sites A.I.M., M.E.R.C., Bobby Ray, I.M.P., florist, funeral, insurance,
   campaign history, merc comparison, military company and intel market.
2. On every page everything that a click presses is pressed once, each time
   from the freshly opened page. A question box is answered with No. After
   every press the client's copy of the campaign must be the server's, byte
   for byte, but for what a visit leaves: pages visited, the last hired merc,
   bookmarks, mail read, words of the M.E.R.C. site heard (the list stands in
   tests/coop_laptop_watch.h), and a kit tried on while its page is open.
   With --shop Bobby Ray's site is open, and all of his pages have to be.
   Then a cart goes through his order form to a place abroad: stock asks first,
   the stamp lies over the form, and both players see that it was paid.
3. A merc is hired at A.I.M. through stock's video call, and lands on both
   clients' rosters, paid once.
Queued input, not physical input or pixels. --miss-transfer is the negative
control: the click goes beside TRANSFER FUNDS, and nobody is hired."""
import argparse
import json
from pathlib import Path
import tempfile
import time

from full_engine_coop_installed_campaign import query, wait_shared
from full_engine_coop_installed_cursor import click
from full_engine_coop_installed_drassen_leg import STRATEGIC, Leg
from full_engine_coop_installed_map_time import press_exit
from full_engine_coop_installed_map_travel import screenshot, set_resolution
from full_engine_coop_installed_movement import _Probe
from full_engine_coop_installed_peaceful_sector import MAP_KEY, RETURNING_MARKER, _input, _ui
from full_engine_coop_installed_process_smoke import (
    READY_MARKER, TACTICAL_PRESENTATION_READY_MARKER, TACTICAL_SERVER_MARKER, ProcessSupervisor, SmokeFailure,
    client_command, free_loopback_port, installed_content_roots, log_text, make_private_directory, make_run_root,
    process_environment, selected_configuration, server_command, wait_for_marker, wait_for_markers,
)

ROOT = Path(__file__).resolve().parents[1]
# Stock's LAPTOP_MODE_* and bookmarks (Laptop/laptop.h), checked by the unit test.
FINANCES, PERSONNEL, HISTORY, FILES, EMAIL = 1, 2, 3, 4, 7
AIM, AIM_MEMBERS, AIM_FACES, AIM_SORT, AIM_ARCHIVES, AIM_POLICIES, AIM_HISTORY, AIM_LINKS = 11, 12, 13, 14, 16, 17, 18, 19
MERC, MERC_ACCOUNT, MERC_NO_ACCOUNT, MERC_FILES = 20, 21, 22, 23
BOBBY_R, BOBBY_R_GUNS, BOBBY_R_AMMO, BOBBY_R_ARMOR, BOBBY_R_MISC, BOBBY_R_USED, BOBBY_R_MAILORDER = range(24, 31)
CHAR_PROFILE = 31
FLORIST, FLORIST_GALLERY, FLORIST_ORDERFORM, FLORIST_CARDS = 33, 34, 35, 36
INSURANCE, INSURANCE_INFO, INSURANCE_CONTRACT, INSURANCE_COMMENTS, FUNERAL, SIRTECH, BROKEN_LINK = range(37, 44)
HISTORY_SUMMARY, HISTORY_IMPORTANT, HISTORY_NEWS, HISTORY_ABOUT = range(44, 48)
COMPARE, COMPARE_MATRIX, COMPARE_ANALYZE, COMPARE_CUSTOMERS = range(48, 52)
COMPANY, COMPANY_CONTRACT = 55, 56
INTEL_BUY, INTEL_SELL, INTEL_ABOUT = 59, 60, 61
BOBBY_R_SHIPMENTS = 63
SITE_AIM, SITE_BOBBY_R, SITE_IMP, SITE_MERC, SITE_FUNERAL, SITE_FLORIST, SITE_INSURANCE = range(7)
SITE_HISTORY, SITE_COMPARE, SITE_WHO, SITE_COMPANY, SITE_ROSTER, SITE_INTEL = range(10, 16)
# The pages: how to get there (a site's bookmark, or none for the laptop's own programs), the page, its index.
PAGES = (
    [(None, mode, 0) for mode in (FINANCES, PERSONNEL, HISTORY, FILES, EMAIL)] +
    [(SITE_AIM, mode, 0) for mode in (AIM, AIM_FACES, AIM_MEMBERS, AIM_SORT, AIM_ARCHIVES, AIM_POLICIES, AIM_HISTORY, AIM_LINKS)] +
    [(SITE_MERC, mode, 0) for mode in (MERC, MERC_NO_ACCOUNT, MERC_ACCOUNT, MERC_FILES)] +
    [(SITE_BOBBY_R, mode, 0) for mode in (BOBBY_R, BOBBY_R_GUNS, BOBBY_R_AMMO, BOBBY_R_ARMOR, BOBBY_R_MISC, BOBBY_R_USED,
                                          BOBBY_R_MAILORDER, BOBBY_R_SHIPMENTS)] +
    [(SITE_IMP, CHAR_PROFILE, page) for page in (0, 1, 12)] +
    [(SITE_FLORIST, mode, 0) for mode in (FLORIST, FLORIST_GALLERY, FLORIST_ORDERFORM, FLORIST_CARDS)] +
    [(SITE_INSURANCE, mode, 0) for mode in (INSURANCE, INSURANCE_INFO, INSURANCE_CONTRACT, INSURANCE_COMMENTS)] +
    [(SITE_FUNERAL, FUNERAL, 0)] +
    [(SITE_HISTORY, mode, 0) for mode in (HISTORY_SUMMARY, HISTORY_IMPORTANT, HISTORY_NEWS, HISTORY_ABOUT)] +
    [(SITE_COMPARE, mode, 0) for mode in (COMPARE, COMPARE_MATRIX, COMPARE_ANALYZE, COMPARE_CUSTOMERS)] +
    [(SITE_COMPANY, mode, 0) for mode in (COMPANY, COMPANY_CONTRACT)] +
    [(SITE_INTEL, mode, 0) for mode in (INTEL_BUY, INTEL_SELL, INTEL_ABOUT)])
# Pages stock itself shows only sometimes: M.E.R.C. and Bobby Ray open their
# sites after some days, and M.E.R.C.'s files need an account.
SOMETIMES = {MERC, MERC_ACCOUNT, MERC_NO_ACCOUNT, MERC_FILES, BOBBY_R, BOBBY_R_GUNS, BOBBY_R_AMMO, BOBBY_R_ARMOR,
             BOBBY_R_MISC, BOBBY_R_USED, BOBBY_R_MAILORDER, BOBBY_R_SHIPMENTS}
SHOP = {page for page in SOMETIMES if page not in (MERC, MERC_ACCOUNT, MERC_NO_ACCOUNT, MERC_FILES)}
SHOP_MARKER = "[co-op entry test] shop seeded: "
# On Bobby Ray's form (BobbyRayLayout.h): the box that opens the list of places, and how wide a place in it is.
PLACE_BOX, PLACE_WIDTH = [197, 18], 174
# CoopCampaignSection::Profiles: a kit is tried on in the merc's profile while the page is open.
PROFILES = 5
KIT_PAGES = {AIM_MEMBERS, MERC_FILES}
ESC = 27


def parse_arguments(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_entry")
    parser.add_argument("--client-executable", type=Path, default=ROOT / "build/full_engine_coop_installed_client")
    parser.add_argument("--installed-data-root", type=Path, default=ROOT.parent / "JA2")
    parser.add_argument("--timeout-seconds", type=float, default=300, help="for the start, and for each page")
    parser.add_argument("--client-resolution", type=int,
                        help="the clients' SCREEN_RESOLUTION (Ja2/local.h ids, e.g. 0 640x480, 2 800x600, 5 1024x768) "
                             "instead of the installed Ja2.ini's")
    parser.add_argument("--screenshot", action="store_true", help="evidence only: save a frame of every page")
    parser.add_argument("--only-open", action="store_true", help="open the pages and hire, without the presses")
    parser.add_argument("--shop", action="store_true",
                        help="Bobby Ray's site is open and a parcel is on its way: all of his pages have to open")
    parser.add_argument("--miss-transfer", action="store_true",
                        help="negative control: click beside TRANSFER FUNDS instead of on it")
    args = parser.parse_args(argv)
    if not 1 <= args.timeout_seconds <= 900:
        parser.error("timeout must be 1..900 seconds")
    if args.client_resolution is not None and not 0 <= args.client_resolution <= 30:
        parser.error("the client resolution must be a Ja2/local.h id")
    return args


def foreign(state):
    """The sections where the copy is not the server's, without what a visit may leave."""
    return [row["section"] for row in state["copy"]
            if row["campaign"] and not (row["section"] == PROFILES and state["mode"] in KIT_PAGES)]


def places(state):
    """What a click presses on the page: one entry for each spot, by its rectangle."""
    return {tuple(spot["rect"]): spot for spot in state["spots"]}


def named(state, text):
    """The working button with that text, or None."""
    return next((spot for spot in state["spots"] if spot["button"] and spot["works"] and spot["text"] == text), None)


def refusal(state):
    """The button that leaves a box and does nothing: No or Cancel, else the only one there is."""
    buttons = [spot for spot in state["spots"] if spot["button"]]
    return next((spot for text in ("NO", "CANCEL") for spot in buttons if spot["text"] == text), buttons[-1] if buttons else None)


def best_offer(quotes, balance):
    """The cheapest merc of A.I.M. who comes for a week without equipment, and what is paid for it."""
    offers = [(quote["total"][2], quote["profile"]) for quote in quotes if quote["status"] == 1 and 0 < quote["total"][2] <= balance]
    if not offers:
        raise SmokeFailure("nobody at A.I.M. comes for the money there is")
    price, profile = min(offers)
    return profile, price


class Laptop:
    """One client's laptop."""

    helped = []

    def __init__(self, client, guard, timeout):
        self.client, self.guard, self.timeout = client, guard, timeout
        self.probe = _Probe(client)
        self.deadline = time.monotonic() + timeout

    def ask(self, verb, *arguments, kind):
        if self.probe.request > 9000:  # a probe's budget
            self.probe = _Probe(self.client)
        reply = self.probe.receive(self.probe.send(verb, *arguments), (kind, "error"), self.deadline, self.guard)
        if reply.get("kind") != kind:
            raise SmokeFailure(f"the client refused {verb} {arguments}: {reply}")
        return reply

    def state(self):
        return self.ask("LAPTOP_UI", kind="laptop_ui")

    def wait(self, predicate, what, within=20):
        until = min(self.deadline, time.monotonic() + within)
        seen = None
        while time.monotonic() < until:
            seen = self.state()
            if predicate(seen):
                return seen
            time.sleep(0.1)
        raise SmokeFailure(f"the laptop never showed {what}: {seen}")

    def press(self, spot, beside=0):
        x, y = spot["point"]
        click(self.probe, self.guard, self.deadline, x, y + beside, "LEFT")

    def open(self):
        self.wait(lambda state: state["complete"], "the whole campaign on this client", 60)
        press_exit(self.probe, self.guard, self.deadline, "laptop")
        opened = self.wait(lambda state: state["open"] and state["spots"] and not state["loading"], "itself")
        if self.client in self.helped:
            return opened
        # Stock's help page lies over the laptop at a game's first visit, and nothing else moves under it.
        self.helped.append(self.client)
        self.wait(lambda state: state["help"], "stock's help on the first visit", 10)
        self.ask("LAPTOP_KEY", ESC, kind="laptop_key")
        return self.wait(lambda state: state["open"] and not state["help"], "itself again when the help is closed", 10)

    def close(self):
        """Esc, as often as stock needs it: boxes and warnings go first."""
        for _ in range(12):
            state = self.state()
            if not state["open"]:
                return
            spot = refusal(state) if state["box"] else None
            if spot:
                self.press(spot)
            else:
                self.ask("LAPTOP_KEY", ESC, kind="laptop_key")
            time.sleep(0.3)
        raise SmokeFailure(f"the laptop did not close: {self.state()}")

    def go(self, page):
        """The page, drawn and at rest, or None when stock shows another one instead."""
        site, mode, index = page
        settled = lambda state: state["open"] and not state["loading"] and state["mode"] == state["shown_mode"]
        if site is not None:
            self.ask("LAPTOP_SITE", site, kind="laptop_go")
            time.sleep(0.2)
            home = self.wait(settled, f"the site {site}")
            if home["mode"] == BROKEN_LINK:
                return None
        self.ask("LAPTOP_GO", mode, index, kind="laptop_go")
        time.sleep(0.2)
        state = self.wait(settled, f"the page {page}")
        return state if state["mode"] == mode else None

    def same(self, what):
        """The copy is the server's, at the latest when the records under way are in."""
        return self.wait(lambda state: not foreign(state), f"the server's campaign after {what}", 10)


def in_the_sector(ui, camera, viewed=False):
    """The won sector is on the screen (`viewed`: behind this player's map), and nothing is asked there."""
    return (ui["ready"] and ui["enabled"] and ui["map_view"] == viewed and not ui["armed"] and
            (viewed or camera["ready"]))


def over_the_won_sector(leg, evidence):
    """One player's laptop over the sector that was just won. Nobody else notices."""
    mine, other = leg.probes
    deadline = time.monotonic() + leg.timeout
    returns = log_text(leg.server).count(RETURNING_MARKER)

    def stands(probe, what, viewed=False):
        ui = camera = None
        while time.monotonic() < deadline:
            ui, camera = _ui(probe, deadline, leg.guard), query(probe, "CAMERA", "camera", deadline, leg.guard)
            if in_the_sector(ui, camera, viewed):
                return ui
            time.sleep(0.1)
        raise SmokeFailure(f"{what}: {ui} {camera}")

    stands(other, "the other player never saw the won sector")
    _input(mine, stands(mine, "the won sector was never shown"), MAP_KEY, deadline, leg.guard)
    stands(mine, "m did not show the map over the won sector", viewed=True)
    laptop = Laptop(leg.clients[0], leg.guard, leg.timeout)
    laptop.ask("LAPTOP_STOCK", kind="laptop_ui")
    laptop.open()
    for page in ((None, PERSONNEL, 0), (None, FINANCES, 0), (SITE_AIM, AIM_FACES, 0), (SITE_INSURANCE, INSURANCE, 0)):
        if not laptop.go(page):
            raise SmokeFailure(f"the page {page} did not open over the won sector")
        evidence["copy"] = laptop.same(f"opening page {page} over the won sector")["copy"]
        if not in_the_sector(_ui(other, deadline, leg.guard), query(other, "CAMERA", "camera", deadline, leg.guard)):
            raise SmokeFailure("one player's laptop took the sector from the other player")
    laptop.close()
    # The laptop's questions had numbers of their own: read on from here.
    mine.offset, mine.partial = leg.clients[0].log_path.stat().st_size, b""
    stands(mine, "the map over the won sector was gone after the laptop", viewed=True)
    press_exit(mine, leg.guard, deadline, "tactical")
    stands(mine, "the sector was not shown again after the laptop")
    if log_text(leg.server).count(RETURNING_MARKER) != returns:
        raise SmokeFailure("a visit to the laptop took everybody back to the map")
    evidence["passed"] = True


def press_everything(laptop, page):
    """Every spot of the page once. Returns what was pressed."""
    pressed = []
    base = laptop.go(page)
    for rect, spot in sorted(places(base).items()) if base else ():
        laptop.deadline = time.monotonic() + laptop.timeout
        state = laptop.state()
        if (not state["open"] or state["box"] or state["mode"] != page[1] or state["imp_page"] != base["imp_page"] or
                state["merc"] != base["merc"] or set(places(state)) != set(places(base))):
            laptop.close()
            laptop.open()
            state = laptop.go(page)
            if not state or rect not in places(state):
                continue  # The page itself went on, as M.E.R.C.'s form after the account is open.
        what = f"{spot['text'] or 'the spot'} at {spot['point']} on page {page}"
        laptop.press(places(state)[rect])
        time.sleep(0.4)
        after = laptop.state()
        if after["open"]:
            after = laptop.same(what)
        pressed.append({"what": what, "to": after["mode"], "box": after["box"], "closed": not after["open"]})
    laptop.close()
    laptop.open()
    # Nothing outlives its page, a kit that was tried on neither.
    left = laptop.wait(lambda state: not any(row["campaign"] for row in state["copy"]), f"a clean copy after page {page}", 10)
    return pressed + [{"left_by_visits": left["copy"]}]


def places_to_send(state):
    """The open list of places on the order form, from the top."""
    return sorted((spot for spot in state["spots"] if not spot["button"] and spot["rect"][2] == PLACE_WIDTH),
                  key=lambda spot: spot["rect"][1])


def buy(laptop, probes, evidence):
    """Bobby Ray's order form: something of two shelves, the first place of the list, Accept Order."""
    laptop.deadline = time.monotonic() + laptop.timeout
    before = laptop.ask("ECONOMY", kind="economy")["balance"]
    for shelf in (BOBBY_R_AMMO, BOBBY_R_MISC):
        state = laptop.go((SITE_BOBBY_R, shelf, 0))
        if not state:
            raise SmokeFailure(f"the shelf {shelf} did not open")
        if not state["box"]:  # Stock's note that a shelf is empty.
            laptop.ask("LAPTOP_KEY", ord("1"), kind="laptop_key")  # Stock's key: the first thing on the page.
            time.sleep(0.5)
            state = laptop.state()
        if state["box"]:
            laptop.press(refusal(state))
            laptop.wait(lambda state: not state["box"], "the shelf again")
    form = laptop.go((None, BOBBY_R_MAILORDER, 0))
    box = next((spot for spot in form["spots"] if not spot["button"] and spot["rect"][2:] == PLACE_BOX), None) if form else None
    if not box:
        raise SmokeFailure("the order form shows no place to send to")
    laptop.press(box)
    laptop.press(places_to_send(laptop.wait(places_to_send, "the list of places"))[0])
    accept = named(laptop.wait(lambda state: named(state, "Accept Order"), "a form that can be sent"), "Accept Order")
    laptop.press(accept)
    # The list begins with the places abroad: stock asks whether that is meant.
    laptop.press(named(laptop.wait(lambda state: named(state, "YES"), "the question about a place abroad"), "YES"))
    # The stamp takes every click on the page: nothing can press the button under it.
    laptop.wait(lambda state: not state["box"] and state["mode"] == BOBBY_R_MAILORDER and not named(state, "Accept Order"),
                "the stamp of an accepted order")
    laptop.same("the order")
    laptop.press(accept)
    laptop.wait(lambda state: state["mode"] == state["shown_mode"] == BOBBY_R and not state["loading"], "the shop after the stamp")
    until, seen = min(laptop.deadline, time.monotonic() + 20), []
    while time.monotonic() < until:
        seen = [query(probe, "ECONOMY", "economy", laptop.deadline, laptop.guard)["balance"] for probe in probes]
        if len(set(seen)) == 1 and seen[0] < before:
            evidence.update(balance=before, paid=before - seen[0])
            return
        time.sleep(0.2)
    raise SmokeFailure(f"the order was not paid for both players: {seen} after {before}")


def hire(laptop, probes, evidence, miss):
    """Stock's video call: Contact, HIRE, One Week, No Equipment, TRANSFER FUNDS."""
    laptop.deadline = time.monotonic() + laptop.timeout
    before = laptop.ask("ECONOMY", kind="economy")
    quotes = laptop.ask("AIM_QUOTES", kind="aim_quotes")
    profile, price = best_offer(quotes["quotes"], before["balance"])
    evidence.update(profile=profile, price=price, balance=before["balance"])
    for index in range(255):
        page = laptop.go((SITE_AIM if index == 0 else None, AIM_MEMBERS, index))
        if page and page["merc"] == profile:
            break
    else:
        raise SmokeFailure(f"A.I.M. never showed merc {profile}")
    for text in ("Contact", "HIRE", "One Week", "No Equipment", "TRANSFER FUNDS"):
        state = laptop.wait(lambda state, text=text: named(state, text), f"the button {text}", 40)
        laptop.press(named(state, text), beside=40 if miss and text == "TRANSFER FUNDS" else 0)
        time.sleep(0.5)
    until = time.monotonic() + (10 if miss else 60)
    hired = []
    while time.monotonic() < until and len(hired) < len(probes):
        economies = [query(probe, "ECONOMY", "economy", laptop.deadline, laptop.guard) for probe in probes]
        hired = [value for value in economies if value["mercenary_count"] == before["mercenary_count"] + 1 and
                 any(actor["profile"] == profile and actor["pending_hire"] for actor in value["roster"])]
        time.sleep(0.2)
    if len(hired) < len(probes):
        raise SmokeFailure(f"merc {profile} is not on the way to both players")
    if any(value["balance"] != before["balance"] - price for value in hired):
        raise SmokeFailure(f"{price} was not paid once: {[value['balance'] for value in hired]} after {before['balance']}")
    # Stock's words of the paid contract, then the merc's arrival, are read and gone.
    state = laptop.wait(lambda state: named(state, "OK"), "stock's note of the paid contract")
    laptop.press(named(state, "OK"))
    evidence["after"] = laptop.same("the hire")["copy"]
    evidence["paid"] = price


def main(argv=None):
    args = parse_arguments(argv)
    fixture, client_exe = (path.resolve(strict=True) for path in (args.fixture_executable, args.client_executable))
    if fixture.name != "full_engine_coop_installed_entry":
        raise SmokeFailure("the laptop probe requires the test-only host")
    installed = args.installed_data_root.resolve(strict=True)
    ja2_ini, configuration = selected_configuration(installed)
    roots = installed_content_roots(installed)
    run = Path(tempfile.mkdtemp(prefix="ja2-coop-laptop-"))
    print(f"Installed laptop logs: {run}", flush=True)
    for name in ("server", "client-a", "client-b"):
        make_run_root(run / name, ja2_ini, configuration, roots)
        make_private_directory(run / f"{name}-state")
        if name != "server" and args.client_resolution is not None:
            set_resolution(run / name / ja2_ini.name, args.client_resolution)
    evidence = {"qualification_scope": "stock_laptop_on_the_replicated_campaign", "seeded_native_fixture": True,
                "physical_input_verified": False, "paint_verified": False, "negative_control": args.miss_transfer,
                "passed": False}
    supervisor = ProcessSupervisor()
    environment = process_environment()
    environment.pop("JA2_COOP_ENTRY_TEST_MODE", None)
    timeout = args.timeout_seconds
    try:
        port = free_loopback_port()
        server = supervisor.start("server", server_command(fixture, run / "server-state", port, "new"), run / "server",
                                  dict(environment, JA2_COOP_ENTRY_TEST_MODE="starter-victory",
                                       **({"JA2_COOP_ENTRY_SHOP": "1"} if args.shop else {})))
        wait_for_marker(server, f"[dedicated] co-op campaign created; admission listening on 127.0.0.1:{port}", timeout)
        clients = [supervisor.start(name, client_command(client_exe, run / f"{name}-state", port), run / name,
                                    environment, driven=True) for name in ("client-a", "client-b")]
        wait_for_markers([(clients[0], READY_MARKER), (clients[1], READY_MARKER), (server, TACTICAL_SERVER_MARKER),
                          (clients[0], TACTICAL_PRESENTATION_READY_MARKER),
                          (clients[1], TACTICAL_PRESENTATION_READY_MARKER)], timeout)
        leg = Leg(server, clients, run, timeout, evidence.setdefault("leg", {}))
        evidence["starter"] = leg.win_here(lambda: over_the_won_sector(leg, evidence.setdefault("won_sector", {})))
        wait_shared(leg.probes, leg.guard, timeout,
                    lambda value: value["campaign"][0]["phase"] == STRATEGIC and
                    not value["campaign"][0]["compression_active"])

        if args.shop:
            wait_for_marker(server, SHOP_MARKER, timeout)
        laptop = Laptop(clients[0], leg.guard, timeout)
        laptop.ask("LAPTOP_STOCK", kind="laptop_ui")
        laptop.open()
        evidence["fresh"] = laptop.same("opening the laptop")["copy"]

        opened, missing = evidence.setdefault("opened", []), evidence.setdefault("not_shown", [])
        for page in PAGES:
            laptop.deadline = time.monotonic() + timeout
            state = laptop.go(page)
            if not state:
                missing.append(page)
                if page[1] not in SOMETIMES or args.shop and page[1] in SHOP:
                    raise SmokeFailure(f"the page {page} did not open")
                continue
            laptop.same(f"opening page {page}")
            opened.append({"page": page, "spots": len(state["spots"])})
            if args.screenshot:
                screenshot(laptop.probe, laptop.guard, laptop.deadline)

        pressed = evidence.setdefault("pressed", {})
        for page in [] if args.only_open else PAGES:
            if page not in missing:
                laptop.deadline = time.monotonic() + timeout
                pressed[str(page)] = press_everything(laptop, page)

        if args.shop:
            buy(laptop, leg.probes, evidence.setdefault("shop", {}))
        hire(laptop, leg.probes, evidence.setdefault("hire", {}), args.miss_transfer)
        laptop.close()

        for client in clients:
            supervisor.stop(client, expected_exit=0, timeout_seconds=30)
        supervisor.stop(server, expected_exit=0, timeout_seconds=120)
        evidence["clean_stop"] = True
        evidence["passed"] = True
        print(f"PASS: stock's laptop showed {len(opened)} pages on the co-op client ({len(missing)} not open yet in this "
              f"campaign); {sum(len(value) - 1 for value in pressed.values())} presses left the copied campaign as the "
              f"server has it; merc {evidence['hire']['profile']} was hired through stock's video call for "
              f"{evidence['hire']['paid']}, once, for both players.", flush=True)
        return 0
    except Exception as error:
        evidence["failure"] = str(error)
        print(f"Installed laptop failed: {error}", flush=True)
        return 1
    finally:
        supervisor.cleanup()
        with (run / "laptop-evidence.json").open("w", encoding="utf-8") as output:
            json.dump(evidence, output, indent=2, default=str)
            output.write("\n")


if __name__ == "__main__":
    raise SystemExit(main())
