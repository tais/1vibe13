"""The shop probe: what the test host's lines say, and what is chosen and counted."""
from pathlib import Path
import tempfile
import unittest
from unittest import mock

import full_engine_coop_installed_shop as shop
from full_engine_coop_installed_process_smoke import SmokeFailure

LOG = ("[co-op entry test] shop dealer: profile=124 dealer=1 actor=70:3 grid=12345\n"
       "[co-op entry test] shop count: balance=45000 goods=61 items=12:1,201:4\n"
       "[dedicated] shop 1 opened: dealer=1 customer=2\n"
       "[co-op entry test] shop count: balance=44900 goods=60 items=\n"
       "[dedicated] shop 1 closed: the customer's player is gone\n")


def thing(slot, price, item=9):
    return {"slot": slot, "item": item, "count": 1, "price": price, "box": [0, 0, 10, 10]}


class ShopProbeTests(unittest.TestCase):
    def test_the_hosts_lines(self):
        self.assertEqual(shop.parse_dealer(LOG), {"profile": 124, "dealer": 1, "slot": 70, "inc": 3, "grid": 12345})
        self.assertIsNone(shop.parse_dealer("nothing"))
        self.assertEqual(shop.parse_counts(LOG), [{"balance": 45000, "goods": 61, "items": {12: 1, 201: 4}},
                                                  {"balance": 44900, "goods": 60, "items": {}}])
        self.assertEqual(shop.CLOSED_LINE.findall(LOG), [("1", "the customer's player is gone")])

    def test_the_cheapest_the_players_can_pay(self):
        goods = [thing(0, 300), thing(1, 0), thing(2, 80), thing(3, 80)]
        self.assertEqual(shop.cheapest(goods, 1000)["slot"], 2)
        self.assertIsNone(shop.cheapest(goods, 79))

    def test_more_of_an_item(self):
        before, after = shop.parse_counts(LOG)
        self.assertEqual(shop.more_of(before, after, 201), -4)
        self.assertEqual(shop.more_of(after, before, 12), 1)

    def test_the_line_for_the_host(self):
        with tempfile.TemporaryDirectory() as folder:
            shop.ask_host(Path(folder), "count", 124, (2, 7))
            self.assertEqual((Path(folder) / "shop-trigger.txt").read_text(encoding="utf-8"), "count 124 2 7\n")
            self.assertFalse((Path(folder) / "shop-trigger.new").exists())

    def test_both_sides_of_the_table_count(self):
        self.assertTrue(shop.on_offer({"players_offer": [thing(0, 1, item=4)], "dealers_offer": []}, 4))
        self.assertTrue(shop.on_offer({"players_offer": [], "dealers_offer": [thing(0, 1, item=4)]}, 4))
        self.assertFalse(shop.on_offer({"players_offer": [], "dealers_offer": [thing(0, 1, item=5)]}, 4))

    def test_nothing_is_offered_that_is_not_there(self):
        with self.assertRaises(SmokeFailure):
            shop.offer(None, None, {"pockets": [thing(5, 0, item=4)]}, 9, 1)

    def test_buying_pays_what_the_screen_said(self):
        table = {"shown": True, "waiting": 0, "asks": False, "held": 0, "money": 1000, "goods": [thing(0, 300), thing(4, 80)],
                 "dealers_offer": [], "players_offer": [], "transaction": [1, 1, 3, 3]}
        answers = [dict(table, dealers_offer=[thing(0, 80)]), dict(table, asks=True, yes=[5, 5, 7, 7]), dict(table, money=920)]
        with mock.patch.object(shop, "press") as pressed, \
                mock.patch.object(shop, "shop_of", side_effect=answers):
            bought = shop.buy(mock.Mock(), None, table, 5)
        self.assertEqual((bought["slot"], bought["paid"]), (4, 80))
        self.assertEqual([call.args[2] for call in pressed.call_args_list], [[0, 0, 10, 10], [1, 1, 3, 3], [5, 5, 7, 7]])

    def test_every_dealer_has_stocks_word(self):
        self.assertEqual({word for _, word in shop.DEALERS.values()}, {"Buy/Sell", "Buy", "Sell", "Repair"})


if __name__ == "__main__":
    unittest.main()
