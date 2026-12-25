"""Battle resume probe helpers."""
from pathlib import Path
import tempfile
import unittest

import full_engine_coop_installed_battle_resume as resume


class BattleResumeProbeTests(unittest.TestCase):
    def test_battle_view_keeps_only_in_sector_actors(self):
        state = {"actors": [{"slot": 0, "grid": 10, "life": 70, "active": True, "in_sector": True},
                            {"slot": 1, "grid": 11, "life": 0, "active": True, "in_sector": False},
                            {"slot": 2, "grid": 12, "life": 40, "active": False, "in_sector": True}]}
        self.assertEqual(resume.battle_view(state), {0: (10, 70)})

    def test_ordered_markers(self):
        text = "\n".join(resume.STOP_MARKERS)
        self.assertTrue(resume.ordered(text, resume.STOP_MARKERS))
        self.assertFalse(resume.ordered("\n".join(reversed(resume.STOP_MARKERS)), resume.STOP_MARKERS))

    def test_pending_hire_is_asked_for_and_recognized(self):
        self.assertFalse(resume.parse_arguments([]).pending_hire)
        self.assertTrue(resume.parse_arguments(["--pending-hire"]).pending_hire)
        # The test host's line (PollAimLandingSeed), not the one of the hire that lands at once.
        line = "[co-op entry test] aim landing hired: path=battle-pending; actor=6:7; profile=3; arrival=2860"
        self.assertIn(resume.PENDING_HIRE_MARKER, line)
        self.assertNotIn(resume.PENDING_HIRE_MARKER, line.replace("battle-pending", "battle"))

    def test_own_mercs_are_compared_by_slot(self):
        self.assertFalse(resume.parse_arguments([]).own_mercs)
        self.assertTrue(resume.parse_arguments(["--own-mercs"]).own_mercs)
        self.assertEqual(resume.owners_by_slot({(0, 5): 0, (3, 9): 1}), resume.owners_by_slot({(0, 7): 0, (3, 2): 1}))
        self.assertNotEqual(resume.owners_by_slot({(0, 5): 0}), resume.owners_by_slot({(0, 5): 1}))

    def test_a_leaked_key_is_found(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            key = bytes(range(0x90, 0xb0))
            with self.assertRaises(resume.SmokeFailure):
                resume.player_key(root)
            (root / resume.KEY_FILE).write_bytes(b"J2PK" + bytes(36) + key + bytes(32))
            self.assertEqual(resume.player_key(root), key)
            server = root / "server"
            server.mkdir()
            (server / "clean.sav").write_bytes(key[:16] + bytes(16))
            self.assertEqual(resume.files_with_key(server, key), [])
            (server / "leak.sav").write_bytes(b"x" + key)
            (server / "leak.log").write_text(key.hex().upper(), encoding="ascii")
            self.assertEqual([Path(path).name for path in resume.files_with_key(server, key)], ["leak.log", "leak.sav"])

    def test_kill_probe_builds_on_the_shared_steps(self):
        import full_engine_coop_installed_battle_kill as kill
        for step in ("start_new_battle", "stop_and_save_battle", "resume_battle", "apply_one_move"):
            self.assertIs(getattr(kill, step), getattr(resume, step))


if __name__ == "__main__":
    unittest.main()
