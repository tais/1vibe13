"""Strategic-map filters probe helpers."""
from pathlib import Path
import re
import unittest

import full_engine_coop_installed_map_filters as probe

ROOT = Path(__file__).resolve().parents[1]


def source(path):
    return (ROOT / path).read_text(encoding="utf-8")


def panel(frames, hatched=probe.HATCHED):
    return {"frames": 3, "filter_frames": frames, "filter_hatched": hatched}


def drawn(states, frames, boxes=4, labels=10, shown=True):
    filters = {name: states[name] for name in probe.FILTERS}
    return {"shown": shown, "panel": panel(frames), "filters": filters, "drawn_boxes": boxes, "town_labels": labels}


class MapFiltersProbeTests(unittest.TestCase):
    def test_the_filters_are_in_the_clients_order(self):
        names = re.search(r"enum class FullEngineCoopClientMapFilter : std::uint8_t \{ ([^}]*) \};",
                          source("Ja2/FullEngineCoopClientMapFilters.h")).group(1)
        self.assertEqual([name.strip().lower() for name in names.split(",")][:-1], list(probe.FILTERS))

    def test_the_frames_are_the_clients(self):
        text = source("Ja2/FullEngineCoopClientMapFilters.h")
        for index, name in enumerate(("Towns", "Mines", "Teams", "Militia", "Airspace", "Items")):
            match = re.search(rf"case Filter::{name}: return on \? (\d+) : (\d+);", text)
            self.assertEqual((int(match.group(1)), int(match.group(2))),
                             (probe.ON_FRAMES[index], probe.OFF_FRAMES[index]), name)

    def test_only_towns_and_teams_work(self):
        text = source("Ja2/FullEngineCoopClientScreen.cpp")
        self.assertIn("return filter == FullEngineCoopClientMapFilter::Towns || "
                      "filter == FullEngineCoopClientMapFilter::Teams;", text)
        self.assertEqual(probe.HATCHED, [name not in ("towns", "teams") for name in probe.FILTERS])

    def test_stocks_defaults_draw_the_on_pictures_of_towns_and_teams(self):
        self.assertEqual(probe.frames(probe.state()), [14, 4, 12, 8, 2, 1])
        self.assertEqual(probe.frames(probe.state(teams=False)), [14, 4, 3, 8, 2, 1])
        self.assertEqual(probe.frames(probe.state(towns=False, airspace=1)), [5, 4, 12, 8, 11, 1])

    def test_the_predicate_checks_state_pictures_hatch_and_layers(self):
        defaults = probe.state()
        frames = probe.frames(defaults)
        self.assertTrue(probe.shows(defaults, 4, lambda count: count == 10)(drawn(defaults, frames)))
        self.assertFalse(probe.shows(defaults)(drawn(defaults, frames, shown=False)))
        self.assertFalse(probe.shows(defaults, 0)(drawn(defaults, frames)))
        self.assertFalse(probe.shows(defaults, 4, lambda count: count == 0)(drawn(defaults, frames)))
        self.assertFalse(probe.shows(probe.state(teams=False))(drawn(defaults, frames)))
        self.assertFalse(probe.shows(defaults)(drawn(defaults, probe.frames(probe.state(teams=False)))))
        unhatched = drawn(defaults, frames)
        unhatched["panel"]["filter_hatched"] = [False] * 6
        self.assertFalse(probe.shows(defaults)(unhatched))

    def test_the_negative_control_only_moves_the_teams_press(self):
        self.assertTrue(probe.parse_arguments(["--miss-button"]).miss_button)
        self.assertFalse(probe.parse_arguments([]).miss_button)
        text = Path(probe.__file__).read_text(encoding="utf-8")
        self.assertIn("point = [teams[0] - 1, teams[1] + teams[3] // 2] if args.miss_button else middle(teams)", text)
        self.assertEqual(text.count("if args.miss_button"), 1)


if __name__ == "__main__":
    unittest.main()
