"""Turn-banner probe helpers."""
import unittest

import full_engine_coop_installed_turn_banner as banner


def view(state, end_turn=True, button=(757, 2, 853, 18), team=0):
    return {"kind": "turn_ui", "ready": True, "state": state, "end_turn": end_turn, "button": list(button),
            "active_team": team}


class TurnBannerProbeTests(unittest.TestCase):
    def test_both_banners_must_offer_the_same_button(self):
        self.assertTrue(banner.players_turn([view(banner.PLAYER_TURN), view(banner.PLAYER_TURN)]))
        self.assertFalse(banner.players_turn([view(banner.PLAYER_TURN), view(banner.PLAYER_TURN, False)]))
        self.assertFalse(banner.players_turn([view(banner.PLAYER_TURN), view(banner.PLAYER_TURN, button=(0, 0, 1, 1))]))
        self.assertFalse(banner.players_turn([view(banner.OTHER_TEAM_TURN, team=1), view(banner.PLAYER_TURN)]))

    def test_own_positions_only_counts_the_players_mercs(self):
        state = {"assigned": [[1, 2]], "actors": [{"slot": 1, "inc": 2, "grid": 10}, {"slot": 3, "inc": 1, "grid": 11}]}
        self.assertEqual(banner.own_positions(state), {(1, 2): 10})


if __name__ == "__main__":
    unittest.main()
