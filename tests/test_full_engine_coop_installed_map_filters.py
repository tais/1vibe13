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
    filters = {name: states.get(name, False) for name in probe.FILTERS}
    return {"shown": shown, "panel": panel(frames), "filters": filters, "drawn_boxes": boxes, "town_labels": labels}


class MapFiltersProbeTests(unittest.TestCase):
    def test_the_filters_are_in_the_clients_order(self):
        names = re.search(r"enum class FullEngineCoopClientMapFilter : std::uint8_t \{ ([^}]*) \};",
                          source("Ja2/FullEngineCoopClientMapFilters.h")).group(1)
        self.assertEqual([name.strip().lower() for name in names.split(",")][:-1], list(probe.FILTERS))

    def test_the_frames_are_the_clients(self):
        text = source("Ja2/FullEngineCoopClientMapFilters.h")
        for index, name in enumerate(("Towns", "Mines", "Teams", "Militia", "Airspace", "Items", "Disease", "Weather",
                                      "Intel")):
            if name == "Disease":
                # The installed options have none, and then the button is not there.
                self.assertEqual((probe.ON_FRAMES[index], probe.OFF_FRAMES[index]), (0, 0))
                continue
            match = re.search(rf"case Filter::{name}: return on \? (\d+) : (\d+);", text)
            self.assertEqual((int(match.group(1)), int(match.group(2))),
                             (probe.ON_FRAMES[index], probe.OFF_FRAMES[index]), name)

    def test_every_filter_works_once_its_record_is_known(self):
        text = source("Ja2/FullEngineCoopClientScreen.cpp")
        self.assertIn("return filter == FullEngineCoopClientMapFilter::Towns || "
                      "filter == FullEngineCoopClientMapFilter::Teams ||\n"
                      "\t\t(filter == FullEngineCoopClientMapFilter::Militia ? MapMilitiaKnown : "
                      "MapKnowledge != nullptr || MapFilters.on(filter));", text)
        self.assertIn("return CoopClientMapFilterOffered(filter) && (CoopClientMapColours() != nullptr || "
                      "MapFilters.on(filter));", text)
        self.assertEqual(probe.HATCHED, [False] * 9)

    def test_militia_boxes_follow_stocks_order_and_places(self):
        self.assertEqual(probe.militia_boxes([0, 0, 0]), [0, 0, 0])
        self.assertEqual(probe.militia_boxes([10, 0, 0]), [1, 0, 0])
        self.assertEqual(probe.militia_boxes([3, 12, 25]), [3, 3, 7])
        self.assertEqual(probe.militia_boxes([0, 0, 299]), [0, 0, 30])
        self.assertEqual(probe.militia_boxes([29, 19, 19]), [10, 10, 10])

    def test_the_landing_lines_are_stocks_english_text(self):
        text = (ROOT / "i18n/_EnglishText.cpp").read_text(encoding="utf-8-sig")
        self.assertIn(f'L"{probe.LANDING_CHOOSE}",', text)
        self.assertIn(f'L"{probe.LANDING_MOVED}%s",', text)

    def test_the_landing_zone_must_be_in_the_page_and_on_the_map(self):
        def value(landing, drawn, text=""):
            return {"country": {"known": True, "landing": landing, "drawn": {"landing": drawn}},
                    "militia": {"note": {"shown": bool(text), "text": text}}}
        moved = probe.LANDING_MOVED + "A10: Farms"
        self.assertTrue(probe.landing_at([10, 1], probe.LANDING_MOVED, True)(value([10, 1], [10, 1], moved)))
        self.assertTrue(probe.landing_at([10, 1], probe.LANDING_MOVED, False)(value([10, 1], [0, 0], moved)))
        self.assertFalse(probe.landing_at([10, 1], probe.LANDING_MOVED, False)(value([10, 1], [10, 1], moved)))
        self.assertFalse(probe.landing_at([10, 1], probe.LANDING_MOVED, True)(value([10, 1], [10, 1])))
        self.assertFalse(probe.landing_at([10, 1], probe.LANDING_MOVED, True)(value([10, 1], [9, 1], moved)))
        self.assertFalse(probe.landing_at([10, 1], probe.LANDING_MOVED, True)(value([9, 1], [10, 1], moved)))

    def test_the_note_lines_are_stocks_english_text(self):
        text = (ROOT / "i18n/_EnglishText.cpp").read_text(encoding="utf-8-sig")
        for line in (probe.TRAINING_LINE, probe.NO_MILITIA_LINE, probe.UNCHANGED_LINE, probe.WEATHER_LINE,
                     probe.INTEL_LINE, probe.INTEL_LABEL[:-1]):
            self.assertIn(f'L"{line}",', text)
        self.assertEqual(probe.NO_MILITIA_SECONDS, 5.35)

    def test_the_note_predicate(self):
        value = {"militia": {"note": {"shown": True, "text": probe.NO_MILITIA_LINE}}}
        self.assertTrue(probe.militia_note(value, probe.NO_MILITIA_LINE))
        self.assertFalse(probe.militia_note(value, probe.TRAINING_LINE))
        self.assertFalse(probe.militia_note(value, None))
        value["militia"]["note"]["shown"] = False
        self.assertTrue(probe.militia_note(value, None))
        self.assertFalse(probe.militia_note(value, probe.NO_MILITIA_LINE))

    def test_a_plots_end_says_that_the_destination_is_unchanged(self):
        def value(plotting=False, shown=True, text=probe.UNCHANGED_LINE):
            return {"plotting": plotting, "militia": {"note": {"shown": shown, "text": text, "ended": "none"}}}
        self.assertTrue(probe.plot_ended_unchanged(value()))
        self.assertFalse(probe.plot_ended_unchanged(value(plotting=True)))
        self.assertFalse(probe.plot_ended_unchanged(value(shown=False)), "a plot that ends without a word")
        self.assertFalse(probe.plot_ended_unchanged(value(text=probe.NO_MILITIA_LINE)), "the older note still there")

    def test_the_tactical_button_leaves_the_note_to_the_map(self):
        def value(shown=False, note=False, ended="hidden"):
            return {"shown": shown, "militia": {"note": {"shown": note, "text": "", "ended": ended}}}
        self.assertTrue(probe.note_left_to_the_map(value()))
        self.assertTrue(probe.note_left_to_the_map(value(ended="timeout")))
        for ended in ("input", "none"):
            self.assertFalse(probe.note_left_to_the_map(value(ended=ended)), ended)
        self.assertFalse(probe.note_left_to_the_map(value(shown=True)))
        self.assertFalse(probe.note_left_to_the_map(value(note=True)))

    def test_stocks_defaults_draw_the_on_pictures_of_towns_and_teams(self):
        self.assertEqual(probe.frames(probe.state()), [14, 4, 12, 8, 2, 1, 0, 37, 39])
        self.assertEqual(probe.frames(probe.state(teams=False)), [14, 4, 3, 8, 2, 1, 0, 37, 39])
        self.assertEqual(probe.frames(probe.state(towns=False, airspace=1)), [5, 4, 12, 8, 11, 1, 0, 37, 39])

    def test_the_predicate_checks_state_pictures_hatch_and_layers(self):
        defaults = probe.state()
        frames = probe.frames(defaults)
        self.assertTrue(probe.shows(defaults, 4, lambda count: count == 10)(drawn(defaults, frames)))
        self.assertFalse(probe.shows(defaults)(drawn(defaults, frames, shown=False)))
        self.assertFalse(probe.shows(defaults, 0)(drawn(defaults, frames)))
        self.assertFalse(probe.shows(defaults, 4, lambda count: count == 0)(drawn(defaults, frames)))
        self.assertFalse(probe.shows(probe.state(teams=False))(drawn(defaults, frames)))
        self.assertFalse(probe.shows(defaults)(drawn(defaults, probe.frames(probe.state(teams=False)))))
        hatched = drawn(defaults, frames)
        hatched["panel"]["filter_hatched"] = [False, True, False, False, True, True, False, False, False]
        self.assertFalse(probe.shows(defaults)(hatched))

    def test_the_negative_control_only_moves_the_teams_press(self):
        self.assertTrue(probe.parse_arguments(["--miss-button"]).miss_button)
        self.assertFalse(probe.parse_arguments([]).miss_button)
        text = Path(probe.__file__).read_text(encoding="utf-8")
        self.assertIn("point = [teams[0] - 1, teams[1] + teams[3] // 2] if args.miss_button else middle(teams)", text)
        self.assertEqual(text.count("if args.miss_button"), 1)

    def test_the_militia_negative_control_only_moves_the_militia_press(self):
        self.assertTrue(probe.parse_arguments(["--miss-militia"]).miss_militia)
        self.assertFalse(probe.parse_arguments([]).miss_militia)
        text = Path(probe.__file__).read_text(encoding="utf-8")
        self.assertIn("point = [militia[0] - 1, militia[1] + militia[3] // 2] if args.miss_militia "
                      "else middle(militia)", text)
        self.assertEqual(text.count("if args.miss_militia"), 1)


if __name__ == "__main__":
    unittest.main()
