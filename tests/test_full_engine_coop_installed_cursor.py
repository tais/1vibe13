"""Cursor probe helpers: the probe's cursor numbers are the C++ enum's."""
from pathlib import Path
import re
import unittest

import full_engine_coop_installed_cursor as cursor

HEADER = Path(__file__).resolve().parents[1] / "Ja2" / "FullEngineCoopClientCursorPolicy.h"


class CursorProbeTests(unittest.TestCase):
    def test_numbers_follow_the_policy_enum(self):
        text = HEADER.read_text(encoding="utf-8")
        body = re.search(r"enum class FullEngineCoopClientCursor : std::uint8_t\s*\{([^}]*)\}", text).group(1)
        body = re.sub(r"//[^\n]*", "", body)
        names = [name.strip() for name in body.split(",") if name.strip()]
        expected = {"Normal": cursor.NORMAL, "Walk": cursor.WALK, "Run": cursor.RUN, "Target": cursor.TARGET,
                    "Punch": cursor.PUNCH, "Knife": cursor.KNIFE, "Throw": cursor.THROW, "Door": cursor.DOOR,
                    "Aid": cursor.AID, "Talk": cursor.TALK, "ExitGrid": cursor.EXIT_GRID, "Look": cursor.LOOK,
                    "Pickup": cursor.PICKUP, "PickupCombat": cursor.PICKUP_COMBAT, "HeldItem": cursor.HELD_ITEM,
                    "ExitNorth": cursor.EXIT_NORTH, "ExitEast": cursor.EXIT_EAST, "ExitSouth": cursor.EXIT_SOUTH,
                    "ExitWest": cursor.EXIT_WEST, "NoExitNorth": cursor.NO_EXIT_NORTH,
                    "NoExitEast": cursor.NO_EXIT_EAST, "NoExitSouth": cursor.NO_EXIT_SOUTH,
                    "NoExitWest": cursor.NO_EXIT_WEST, "ConfirmExitNorth": cursor.CONFIRM_EXIT_NORTH,
                    "ConfirmExitEast": cursor.CONFIRM_EXIT_EAST, "ConfirmExitSouth": cursor.CONFIRM_EXIT_SOUTH,
                    "ConfirmExitWest": cursor.CONFIRM_EXIT_WEST, "MapFoot": cursor.MAP_FOOT,
                    "MapConfirm": cursor.MAP_CONFIRM, "AidActive": cursor.AID_ACTIVE}
        self.assertEqual({name: index for index, name in enumerate(names)}, expected)


if __name__ == "__main__":
    unittest.main()
