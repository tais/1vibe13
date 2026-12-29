"""Stock laptop probe helpers."""
from pathlib import Path
import re
import unittest

import full_engine_coop_installed_laptop as probe

ROOT = Path(__file__).resolve().parents[1]


def enumeration(path, first):
    """The names of the enum in a header that begins with `first`, in order."""
    text = (ROOT / path).read_text(encoding="latin-1")
    body = re.search(rf"enum\s*\w*\s*\{{\s*({first}\b.*?)\}}", text, re.S).group(1)
    body = re.sub(r"//[^\n]*", "", body)
    return [name.split("=")[0].strip() for name in body.split(",") if name.strip()]


def spot(text, works=True, button=True, rect=(1, 2, 3, 4)):
    return {"rect": list(rect), "point": [2, 3], "button": button, "works": works, "text": text}


class LaptopProbeTests(unittest.TestCase):
    def test_the_pages_are_stocks(self):
        modes = enumeration("Laptop/laptop.h", "LAPTOP_MODE_NONE")
        for name, value in {"FINANCES": probe.FINANCES, "PERSONNEL": probe.PERSONNEL, "HISTORY": probe.HISTORY,
                            "FILES": probe.FILES, "EMAIL": probe.EMAIL, "AIM": probe.AIM, "AIM_MEMBERS": probe.AIM_MEMBERS,
                            "AIM_MEMBERS_FACIAL_INDEX": probe.AIM_FACES, "AIM_MEMBERS_SORTED_FILES": probe.AIM_SORT,
                            "AIM_MEMBERS_ARCHIVES": probe.AIM_ARCHIVES, "AIM_POLICIES": probe.AIM_POLICIES,
                            "AIM_HISTORY": probe.AIM_HISTORY, "AIM_LINKS": probe.AIM_LINKS, "MERC": probe.MERC,
                            "MERC_ACCOUNT": probe.MERC_ACCOUNT, "MERC_NO_ACCOUNT": probe.MERC_NO_ACCOUNT,
                            "MERC_FILES": probe.MERC_FILES, "BOBBY_R": probe.BOBBY_R, "BOBBY_R_MAILORDER": probe.BOBBY_R_MAILORDER,
                            "BOBBYR_SHIPMENTS": probe.BOBBY_R_SHIPMENTS,
                            "CHAR_PROFILE": probe.CHAR_PROFILE, "FLORIST": probe.FLORIST, "FLORIST_CARD_GALLERY": probe.FLORIST_CARDS,
                            "INSURANCE": probe.INSURANCE, "INSURANCE_COMMENTS": probe.INSURANCE_COMMENTS,
                            "FUNERAL": probe.FUNERAL, "BROKEN_LINK": probe.BROKEN_LINK,
                            "CAMPAIGNHISTORY_SUMMARY": probe.HISTORY_SUMMARY, "CAMPAIGNHISTORY_ABOUTTUS": probe.HISTORY_ABOUT,
                            "MERCCOMPARE_MAIN": probe.COMPARE, "MERCCOMPARE_CUSTOMERS": probe.COMPARE_CUSTOMERS,
                            "PMC_MAIN": probe.COMPANY, "PMC_CONTRACT_MILITIA": probe.COMPANY_CONTRACT,
                            "INTELMARKET_BUYINFO": probe.INTEL_BUY, "INTELMARKET_SELLINFO": probe.INTEL_SELL,
                            "INTELMARKET_ABOUT": probe.INTEL_ABOUT}.items():
            self.assertEqual(modes.index(f"LAPTOP_MODE_{name}"), value, name)

    def test_the_sites_are_stocks_bookmarks(self):
        self.assertEqual(enumeration("Laptop/laptop.h", "AIM_BOOKMARK")[:7],
                         [f"{name}_BOOKMARK" for name in ("AIM", "BOBBYR", "IMP", "MERC", "FUNERAL", "FLORIST", "INSURANCE")])
        self.assertEqual(probe.SITE_INSURANCE, 6)
        self.assertEqual(enumeration("Laptop/laptop.h", "AIM_BOOKMARK")[probe.SITE_HISTORY:probe.SITE_INTEL + 1],
                         [f"{name}_BOOKMARK" for name in ("CAMPAIGNHISTORY", "MERCCOMPARE", "WHO", "PMC", "MILITIAROSTER",
                                                          "INTELMARKET")])

    def test_the_buttons_are_named_as_in_the_english_game(self):
        text = (ROOT / "i18n/_EnglishText.cpp").read_text(encoding="utf-8", errors="replace")
        for name in ("Contact", "HIRE", "One Week", "No Equipment", "TRANSFER FUNDS", "OK", "NO", "YES", "Accept Order"):
            self.assertIn(f'L"{name}"', text)

    def test_only_a_visits_marks_and_an_open_kit_are_allowed(self):
        row = lambda section, campaign, visit=0: {"section": section, "campaign": campaign, "visit": visit}
        self.assertEqual(probe.foreign({"mode": probe.EMAIL, "copy": [row(6, 0, 1), row(4, 0, 9)]}), [])
        self.assertEqual(probe.foreign({"mode": probe.EMAIL, "copy": [row(7, 4), row(probe.PROFILES, 1)]}), [7, probe.PROFILES])
        self.assertEqual(probe.foreign({"mode": probe.AIM_MEMBERS, "copy": [row(probe.PROFILES, 30)]}), [])
        sections = (ROOT / "Multiplayer/CoopCampaignSections.h").read_text(encoding="utf-8")
        self.assertIn(f"Profiles = {probe.PROFILES}", sections)

    def test_a_box_is_left_without_a_yes(self):
        box = {"spots": [spot("YES"), spot("NO"), spot("", button=False)]}
        self.assertEqual(probe.refusal(box)["text"], "NO")
        self.assertEqual(probe.refusal({"spots": [spot("OK")]})["text"], "OK")
        self.assertIsNone(probe.refusal({"spots": []}))

    def test_a_grayed_button_is_not_pressed(self):
        self.assertIsNone(probe.named({"spots": [spot("HIRE", works=False)]}, "HIRE"))
        self.assertEqual(probe.named({"spots": [spot("HANG UP"), spot("HIRE")]}, "HIRE")["text"], "HIRE")

    def test_the_cheapest_week_that_can_be_paid_is_hired(self):
        quote = lambda profile, week, status=1: {"profile": profile, "status": status, "total": [1, 2, week, 4, 5, 6]}
        self.assertEqual(probe.best_offer([quote(3, 900), quote(4, 700), quote(5, 10, 4), quote(6, 0)], 1000), (4, 700))
        with self.assertRaises(probe.SmokeFailure):
            probe.best_offer([quote(3, 900)], 100)

    def test_the_order_form_is_stocks(self):
        layout = re.sub(r"\s+", " ", (ROOT / "Laptop/BobbyRayLayout.h").read_text(encoding="utf-8"))
        width = lambda name: re.search(rf"result\.{name} = \{{ [^,]*, [^,]*, (\d+), (\d+)\}};", layout).groups()
        self.assertEqual([int(size) for size in width("selectedDestination")], probe.PLACE_BOX)
        self.assertIn("destinationList.width - 8, fontHeight + 3", layout)
        self.assertEqual(int(width("destinationList")[0]) - 8, probe.PLACE_WIDTH)
        low, high = spot("", button=False, rect=(9, 40, 174, 12)), spot("", button=False, rect=(9, 28, 174, 12))
        other = spot("", button=False, rect=(9, 10, 197, 18))
        self.assertEqual(probe.places_to_send({"spots": [other, low, spot("Accept Order"), high]}), [high, low])

    def test_the_won_sector_is_on_the_screen_or_behind_the_map(self):
        ui = lambda **changes: dict({"ready": True, "enabled": True, "map_view": False, "armed": False}, **changes)
        self.assertTrue(probe.in_the_sector(ui(), {"ready": True}))
        self.assertFalse(probe.in_the_sector(ui(), {"ready": False}))
        self.assertFalse(probe.in_the_sector(ui(armed=True), {"ready": True}))
        self.assertFalse(probe.in_the_sector({"ready": False}, {"ready": True}))
        self.assertTrue(probe.in_the_sector(ui(map_view=True), {"ready": False}, viewed=True))
        self.assertFalse(probe.in_the_sector(ui(), {"ready": True}, viewed=True))

    def test_every_page_is_once_in_the_list(self):
        self.assertEqual(len(set(probe.PAGES)), len(probe.PAGES))
        self.assertTrue(probe.SOMETIMES <= {page[1] for page in probe.PAGES})
        self.assertEqual({page[1] for page in probe.PAGES if page[0] == probe.SITE_BOBBY_R}, probe.SHOP)

    def test_the_shop_is_opened_by_the_host(self):
        host = (ROOT / "tests/full_engine_coop_installed_entry.cpp").read_text(encoding="utf-8")
        self.assertIn(probe.SHOP_MARKER, host)
        self.assertIn('getenv("JA2_COOP_ENTRY_SHOP")', host)


if __name__ == "__main__":
    unittest.main()
