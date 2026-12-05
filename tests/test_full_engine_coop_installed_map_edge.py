"""Map-edge probe helpers: the test host's band report, the walk order and the
server lines the probe waits for."""
from pathlib import Path
import unittest

import full_engine_coop_installed_map_edge as edge

RUNTIME = Path(__file__).resolve().parents[1] / "Ja2" / "DedicatedCoopRuntime.cpp"


class MapEdgeProbeTests(unittest.TestCase):
    def test_band_tiles_reads_the_last_report_for_that_edge_and_sector(self):
        text = "\n".join([
            "[co-op entry test] edge-band east sector=9,1,0 count=3 grids=5,6,7",
            "[co-op entry test] edge-band west sector=9,1,0 count=1 grids=9",
            "[co-op entry test] edge-band east sector=10,1,0 count=1 grids=11",
            "[co-op entry test] edge-band east sector=9,1,0 count=2 grids=8,4"])
        self.assertEqual(edge.band_tiles(text, "east", (9, 1, 0)), [8, 4])
        self.assertEqual(edge.band_tiles(text, "west", (9, 1, 0)), [9])
        self.assertEqual(edge.band_tiles(text, "east", (10, 1, 0)), [11])
        self.assertIsNone(edge.band_tiles(text, "south", (9, 1, 0)))

    def test_an_empty_band_reports_no_tiles(self):
        line = "[co-op entry test] edge-band north sector=9,1,0 count=0 grids="
        self.assertEqual(edge.band_tiles(line, "north", (9, 1, 0)), [])

    def test_nearest_tiles_come_first_counting_a_diagonal_step_as_one(self):
        # 160 columns: grid 165 is row 1, column 5.
        self.assertEqual(edge.nearest_first(165, [330, 5, 170, 6], 160), [5, 6, 170, 330])

    def test_the_server_prints_the_lines_the_probe_waits_for(self):
        text = RUNTIME.read_text(encoding="utf-8")
        self.assertIn('"[dedicated] map-edge exit accepted to (%u,%u) across edge %u, %u minute(s), %zu mercs, %s\\n"',
                      text)
        self.assertIn('"[dedicated] map-edge travel to (%u,%u) started, arriving in %u minute(s)\\n"', text)
        self.assertIn('"[dedicated] map-edge group relocated to (%u,%u,%u)\\n"', text)
        self.assertIn('"[dedicated] peaceful sector entered (%d,%d,%d)\\n"', text)
        for marker in (edge.ACCEPTED_MARKER, edge.TRAVEL_MARKER, edge.RELOCATED_MARKER, edge.ENTERED_MARKER):
            self.assertIn(marker, text)


if __name__ == "__main__":
    unittest.main()
