"""AIM landing probe helpers (wall 4)."""
import unittest

import full_engine_coop_installed_aim_landing as landing

HIRED = ("[co-op entry test] aim landing hired: path={path}; actor=4:11; profile=0; arrival={arrival}; landing={x},{y}; "
         "contract-end=13740; minute=1860; world={world}; enemies={enemies}; balance=45000; finance=3; history=5; ledgers=1")
WAIT = ("[dedicated] AIM landing waits for the {reason}: actor=4:11; landing={x},{y}; world={world}; "
        "minute={before}->{after}; contract-end=13380; overdue=0")
LANDED = ("[dedicated] AIM merc landed: path={path}; actor=4:11; landing={x},{y}; group=2:1; minute={minute}; "
          "contract-end={end}; world={world}")
REBOOKED = ("[co-op entry test] aim landing rebooked: path={path}; actor=4:11; arrival={arrival}; minute={minute}; "
            "balance={balance}; finance=3; history={history}; ledgers=1; world={world}; battle={battle}")
SETTLED = ("[co-op entry test] aim landing settled: path={path}; actor=4:11; squad=1; group=2; sector={x},{y},0; "
           "in-sector=0; contract-end={end}; arrived-minute={minute}; minute={minute}; balance={balance}; finance=3; "
           "history={history}; ledgers=1; delayed-hire-events={events}; world={world}; "
           "before={balance_before},3,{history_before},1")


def log(path="map", x=9, y=1, minute=1863, end=None, balance=45000, history=5, events=0, waits=None,
        landed_world="0,0,-1", landings=1, balance_before=45000, history_before=5, rebooks=None):
    """A server log; `rebooks` maps a wait's minute to the (balance, history) the test host read after it,
    or None to leave that wait unseen (default: the hire's values for every wait)."""
    end = landing.stock_contract_end(minute, 7) if end is None else end
    lines = [HIRED.format(path=path, arrival=1861, x=x, y=y, world="0,0,-1", enemies=0)]
    for reason, before, after, world in waits if waits is not None else [("map", 1861, 1862, "9,1,0")]:
        lines.append(WAIT.format(reason=reason, x=x, y=y, world=world, before=before, after=after))
        seen = (45000, 5) if rebooks is None or after not in rebooks else rebooks[after]
        if seen is not None:
            lines.append(REBOOKED.format(path=path, arrival=after, minute=before, balance=seen[0], history=seen[1],
                                         world=world, battle=int(reason == "battle")))
    for _ in range(landings):
        lines.append(LANDED.format(path=landing.expected_landed_path(path), x=x, y=y, minute=minute, end=end,
                                   world=landed_world))
    lines.append(SETTLED.format(path=path, x=x, y=y, end=end, minute=minute, balance=balance, history=history,
                                events=events, world=landed_world, balance_before=balance_before,
                                history_before=history_before))
    return "\n".join(lines) + "\n"


class AimLandingProbeTests(unittest.TestCase):
    def test_stock_contract_end_is_the_landing_hour_after_the_days(self):
        self.assertEqual(landing.stock_contract_end(2250, 7), 12300)  # 13:30 day 1 -> 13:00 day 8
        self.assertEqual(landing.stock_contract_end(1861, 7), 11940)  # 07:01 day 1 -> 07:00 day 8
        self.assertEqual(landing.stock_contract_end(2879, 1), 4260)   # 23:59 -> 23:00 a day later

    def test_lines_parse_to_integers(self):
        [row] = landing.records(landing.WAITS, WAIT.format(reason="battle", x=9, y=1, world="9,1,0", before=7, after=8))
        self.assertEqual((row["reason"], row["slot"], row["incarnation"], row["wz"], row["before"], row["after"]),
                         ("battle", 4, 11, 0, 7, 8))
        [row] = landing.records(landing.WAITS, WAIT.format(reason="next minute", x=9, y=2, world="9,1,0", before=7,
                                                           after=9).replace("overdue=0", "overdue=1"))
        self.assertEqual((row["reason"], row["before"], row["after"]), ("next minute", 7, 9))
        [row] = landing.records(landing.LANDED, LANDED.format(path="beside-loaded-world", x=9, y=2, minute=1862,
                                                             end=11940, world="9,1,0"))
        self.assertEqual((row["path"], row["y"], row["group"], row["end"]), ("beside-loaded-world", 2, 2, 11940))

    def test_a_clean_map_landing_has_no_problems(self):
        self.assertEqual(landing.landing_problems("map", log()), [])

    def test_a_clean_battle_then_map_landing_has_no_problems(self):
        waits = [("battle", 1861, 1862, "9,1,0"), ("battle", 1862, 1863, "9,1,0"), ("map", 1863, 1864, "9,1,0")]
        self.assertEqual(landing.landing_problems("battle", log(path="battle", minute=1864, waits=waits)), [])
        self.assertIn("the landing did not first wait for the battle",
                      landing.landing_problems("battle", log(path="battle")))
        # The battle's own history line comes before the landing, not with it,
        # and before the map wait the test host saw after the victory.
        won = log(path="battle", minute=1864, waits=waits, history=6, history_before=6, rebooks={1864: (45000, 6)})
        self.assertEqual(landing.landing_problems("battle", won), [])
        self.assertTrue(any("between the hire and the landing" in problem
                            for problem in landing.landing_problems("map", log(history=6, history_before=6))))

    def test_a_beside_landing_never_waits_and_keeps_a9(self):
        clean = log(path="beside", y=2, minute=1862, waits=[], landed_world="9,1,0")
        self.assertEqual(landing.landing_problems("beside", clean), [])
        waited = log(path="beside", y=2, minute=1862, landed_world="9,1,0")
        self.assertTrue(any("waited" in problem for problem in landing.landing_problems("beside", waited)))
        unloaded = log(path="beside", y=2, minute=1862, waits=[])
        self.assertTrue(any("A9 did not stay loaded" in problem for problem in landing.landing_problems("beside", unloaded)))

    def test_double_landings_money_ledgers_and_leftover_events_are_problems(self):
        self.assertIn("expected exactly one landing, found 2", landing.landing_problems("map", log(landings=2)))
        self.assertTrue(any("money or a ledger" in problem for problem in landing.landing_problems("map", log(balance=44000))))
        self.assertTrue(any("money or a ledger" in problem for problem in landing.landing_problems("map", log(history=6))))
        self.assertTrue(any("landing changed" in problem
                            for problem in landing.landing_problems("battle", log(path="battle", history=7, history_before=6,
                                                                                  waits=[("battle", 1861, 1862, "9,1,0"),
                                                                                         ("map", 1862, 1863, "9,1,0")]))))
        self.assertTrue(any("delayed-hire events remain" in problem for problem in landing.landing_problems("map", log(events=1))))
        self.assertTrue(any("not stock's" in problem for problem in landing.landing_problems("map", log(end=12300))))

    def test_every_wait_is_seen_and_moves_no_money_or_ledger(self):
        unseen = log(rebooks={1862: None})
        self.assertTrue(any("did not see the wait to minute 1862" in problem
                            for problem in landing.landing_problems("map", unseen)))
        charged = log(rebooks={1862: (44000, 5)})
        self.assertTrue(any("map wait to minute 1862 changed the money or a ledger" in problem
                            for problem in landing.landing_problems("map", charged)))
        waits = [("battle", 1861, 1862, "9,1,0"), ("map", 1862, 1863, "9,1,0")]
        logged = log(path="battle", waits=waits, history=6, history_before=6, rebooks={1862: (45000, 6), 1863: (45000, 6)})
        self.assertTrue(any("battle wait to minute 1862 changed the money or a ledger" in problem
                            for problem in landing.landing_problems("battle", logged)))

    def test_the_reentered_sector_must_stay_with_its_clock_running(self):
        self.assertEqual(landing.reentry_problems(2, 2, 111700, 111710), [])
        self.assertTrue(any("back to the map again" in problem for problem in landing.reentry_problems(2, 3, 111700, 111710)))
        self.assertTrue(any("clock did not run" in problem for problem in landing.reentry_problems(2, 2, 111700, 111701)))
        self.assertTrue(any("never agreed" in problem for problem in landing.reentry_problems(2, 2, None, 111710)))

    def test_a_landing_waiting_across_a_resume_lands_once_at_its_booked_minute(self):
        before = log().split("\n")
        before_stop = "\n".join(line for line in before if "AIM merc landed" not in line and "settled" not in line)
        resumed = ("[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:1\n" +
                   LANDED.format(path="map", x=9, y=1, minute=1862, end=landing.stock_contract_end(1862, 7),
                                 world="0,0,-1").replace("actor=4:11", "actor=4:2") + "\n")
        self.assertEqual(landing.resumed_landing_problems(before_stop, resumed), [])
        self.assertEqual(landing.check_landing("map", resumed, before_stop), [])
        late = resumed.replace("minute=1862", "minute=1863")
        self.assertTrue(any("not the booked 1862" in problem for problem in landing.resumed_landing_problems(before_stop, late)))
        self.assertTrue(any("landed before the stop" in problem
                            for problem in landing.resumed_landing_problems(log(), resumed)))
        self.assertTrue(any("did not resume" in problem for problem in landing.resumed_landing_problems(
            before_stop, resumed.replace("co-op campaign resumed", "co-op campaign created"))))
        self.assertTrue(any("exactly one landing after the resume, found 0" in problem
                            for problem in landing.resumed_landing_problems(before_stop, resumed.split("\n")[0])))

    def test_an_overdue_landing_across_a_resume_is_booked_again_and_lands_once(self):
        before = log().split("\n")
        before_stop = "\n".join(line for line in before if "AIM merc landed" not in line and "settled" not in line)
        before_stop += ("[co-op entry test] aim landing overdue: actor=4:11; arrival=1862; minute=1861->1865; "
                        "events=1\n")
        rebooked = WAIT.format(reason="next minute", x=9, y=1, world="0,0,-1", before=1862, after=1866)
        landed = LANDED.format(path="map", x=9, y=1, minute=1866, end=landing.stock_contract_end(1866, 7),
                               world="0,0,-1")
        resumed = "[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:1\n" + rebooked + "\n" + landed + "\n"
        self.assertEqual(landing.resumed_landing_problems(before_stop, resumed, overdue=True), [])
        self.assertEqual(landing.check_landing("map", resumed, before_stop, overdue=True), [])
        # Without the overdue flag the same logs break the plain rule (landed late, waited again).
        self.assertTrue(landing.resumed_landing_problems(before_stop, resumed))
        unbooked = "[dedicated] co-op campaign resumed; admission listening on 127.0.0.1:1\n" + landed + "\n"
        self.assertTrue(any("not booked again once" in problem for problem in
                            landing.resumed_landing_problems(before_stop, unbooked, overdue=True)))
        elsewhen = resumed.replace("minute=1866; contract-end=", "minute=1867; contract-end=")
        self.assertTrue(any("not the rebooked 1866" in problem for problem in
                            landing.resumed_landing_problems(before_stop, elsewhen, overdue=True)))
        no_jump = "\n".join(line for line in before_stop.split("\n") if "aim landing overdue" not in line)
        self.assertTrue(any("did not move the clock" in problem for problem in
                            landing.resumed_landing_problems(no_jump, resumed, overdue=True)))

    def test_overdue_needs_the_resume(self):
        self.assertTrue(landing.parse_arguments(["--resume-before-landing", "--overdue"]).overdue)
        import contextlib, io
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            landing.parse_arguments(["--overdue"])

    def test_waits_must_book_one_landing_later_each_time(self):
        jumbled = [("map", 1861, 1862, "9,1,0"), ("map", 1863, 1864, "9,1,0")]
        self.assertTrue(any("one after the other" in problem
                            for problem in landing.landing_problems("map", log(minute=1864, waits=jumbled))))

    def test_the_old_refusal_is_a_failure(self):
        text = log() + "[dedicated] checked AIM arrival failed: code=1; mutation=0\n"
        self.assertIn("server log has '[dedicated] checked AIM arrival failed'", landing.landing_problems("map", text))

    def test_roster_rows(self):
        economy = {"roster": [{"actor": [4, 11], "pending_hire": False, "in_sector": False, "between": False,
                               "assignment": 1, "group": [2, 1], "sector": [9, 1, 0], "contract_end_minutes": 11940,
                               "arrival_minutes": 0}]}
        self.assertTrue(landing.placed_on(economy, (4, 11), (9, 1, 0), 11940))
        self.assertFalse(landing.placed_on(economy, (4, 11), (9, 2, 0), 11940))
        self.assertFalse(landing.pending_on(economy, (4, 11), 1861))
        economy["roster"].append(dict(economy["roster"][0]))
        self.assertIsNone(landing.roster_row(economy, (4, 11)))


if __name__ == "__main__":
    unittest.main()
