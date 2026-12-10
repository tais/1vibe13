"""Shared helpers for the strategic map's assignment probes.

This was the O key's assignment probe until S2f retired the O key: every
assignment now goes through stock's assignment menu on the team list
(full_engine_coop_installed_assign_menu.py, its order_by_menu helper for the
other probes). What stays is shared: a merc's assignment in a GROUPS reply,
one Screen key against a fresh view, the shared balance both replicas agree
on, and waiting until both replicas show an assignment.
"""
import time

from full_engine_coop_installed_campaign import paired_query, scoped_input, wait_ui
from full_engine_coop_installed_process_smoke import SmokeFailure

CHECKPOINT_MARKER = "[dedicated] post-combat strategic checkpoint committed"
SET_ASSIGNMENT = 14
# Co-op assignment codes (DedicatedCoopAssignmentKind).
SQUAD, DOCTOR, REPAIR, TRAIN_SELF, TRAIN_MILITIA = 1, 2, 4, 5, 6
# Native assignment values (Strategic/Assignments.h): squads are below ON_DUTY.
NATIVE_ON_DUTY = 40
# DedicatedCoopAssignmentCode::Refused (a stock gate said no).
ASSIGNMENT_REFUSED = 6
DRIVER_REFUSED = "unexpected or repeated movement probe response"
MAXIMUM_KEY_RETRIES = 5


def member_assignment(groups_reply, actor):
    """(group identity, native assignment) of the merc in one GROUPS reply."""
    for group in groups_reply.get("groups", []):
        for member in group.get("members", []):
            if [member["slot"], member["inc"]] == list(actor):
                return [group["slot"], group["inc"]], member["assignment"]
    return None, None


def press(probe, guard, deadline, predicate, key):
    """Queue one Screen key against a fresh view matching `predicate`. The
    driver refuses a key when the view moved on between reading and queuing
    (or the queue was not idle yet); then re-read and press again, as a player
    would. Returns the view the key was pressed against."""
    for _ in range(MAXIMUM_KEY_RETRIES):
        ui = wait_ui(probe, deadline, guard, predicate)
        try:
            scoped_input(probe, ui, key, deadline, guard)
            return ui
        except Exception as error:  # the driver's refusal arrives as an error reply
            if DRIVER_REFUSED not in str(error):
                raise
            time.sleep(0.3)
    raise SmokeFailure(f"the Screen driver kept refusing key {key}")


def shared_balance(probes, guard, timeout, predicate=lambda balance: True):
    """The shared balance once both replicas report the same ready economy."""
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        replies = paired_query(probes, "ECONOMY", "economy", deadline, guard)
        last = [reply.get("balance") for reply in replies]
        if all(reply.get("ready") and reply.get("available", True) for reply in replies) and \
                last[0] is not None and last[0] == last[1] and predicate(last[0]):
            return last[0]
        time.sleep(0.2)
    raise SmokeFailure(f"the replicas never agreed on the expected balance; last={last}")


def wait_assignment(probes, guard, actor, predicate, timeout, what):
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        replies = paired_query(probes, "GROUPS", "groups", deadline, guard)
        last = [member_assignment(reply, actor) for reply in replies]
        if all(value[1] is not None and predicate(value[1]) for value in last) and last[0] == last[1]:
            return last[0]
        time.sleep(0.2)
    raise SmokeFailure(f"replicas never showed {what} for {actor}; last={last}")
