"""The two windows stock opens over the strategic map for a battle, as a co-op client drew them last (the MAP reply's
"placement" and "autoresolve"), and the clicks players answer them with: the squad's places before a sector is
attacked, and the autoresolve."""

import time

from full_engine_coop_installed_process_smoke import SmokeFailure

# The buttons, in the order of their enums (CoopClientPlacementHand.h, CoopClientAutoResolveButtons.h).
CLEAR, SPREAD, GROUP, PLACED = range(4)
PAUSE, PLAY, FAST, FINISH, YES, NO, BANDAGE, RETREAT, DONE_WIN, DONE_LOSE = range(10)


def window(probe, name, guard, deadline):
    """What the client drew of this window in its last frame; None while it does not stand."""
    reply = probe.receive(probe.send("MAP", 9, 1), ("map", "error"), deadline, guard)
    seen = reply.get(name) if reply.get("kind") == "map" else None
    return seen if isinstance(seen, dict) and seen.get("shown") else None


def click_button(probe, button, guard, deadline):
    x, y, width, height = button["rect"]
    reply = probe.receive(probe.send("CLICK", x + width // 2, y + height // 2, "LEFT"), ("click", "error"), deadline, guard)
    if reply.get("kind") != "click" or not reply.get("queued"):
        raise SmokeFailure(f"the click on {button} was not queued: {reply}")


def next_placement_click(seen, pressed):
    """The button this player presses now: Spread, and Done once their mercs stand; None = wait."""
    wanted = SPREAD if pressed is None else PLACED if pressed == SPREAD else None
    return wanted if wanted is not None and seen["picture"] and seen["buttons"][wanted]["enabled"] else None


def place_squads(probes, guard, timeout):
    """Go to Sector was pressed for a battle whose mercs stock lets the players place: everybody spreads their own and
    presses Done. Returns what the clients showed when the last player was done."""
    deadline = time.monotonic() + timeout
    pressed, shown = [None] * len(probes), None
    while time.monotonic() < deadline:
        seen = [window(probe, "placement", guard, deadline) for probe in probes]
        if any(seen):
            shown = seen
        elif shown:
            return shown
        for index, value in enumerate(seen):
            button = next_placement_click(value, pressed[index]) if value else None
            if button is not None:
                click_button(probes[index], value["buttons"][button], guard, deadline)
                pressed[index] = button
        time.sleep(0.2)
    raise SmokeFailure(f"the squad was not placed (pressed {pressed}): {shown}")


def next_autoresolve_click(seen):
    """Done when it is over, No to an offer of surrender, or else the button that fights on to the end."""
    for button in (DONE_WIN, DONE_LOSE, NO, FINISH):
        if seen["buttons"][button]["enabled"] and not seen["buttons"][button]["down"]:
            return button
    return None


def finish_autoresolve(probes, guard, timeout):
    """If stock's autoresolve window stands, a player lets the battle run to its end and presses Done. True when it
    stood."""
    deadline = time.monotonic() + timeout
    stood, last = False, None
    while time.monotonic() < deadline:
        seen = window(probes[0], "autoresolve", guard, deadline)
        if not seen:
            return stood
        stood = True
        button = next_autoresolve_click(seen)
        if button is not None and button != last:
            click_button(probes[0], seen["buttons"][button], guard, deadline)
        last = button
        time.sleep(0.5)
    raise SmokeFailure(f"the autoresolve did not end: {seen}")
