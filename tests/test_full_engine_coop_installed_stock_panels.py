"""The stock-panel pictures: reading, comparing and what the single-player game must say."""
from pathlib import Path
import struct
import tempfile
import unittest
import zlib

import full_engine_coop_installed_stock_panels as panels
from full_engine_coop_installed_process_smoke import SmokeFailure

LOG = ("[single player]   41 s  picture team: top 648 size 1024x768 radar 887,667,88,44\n"
       "noise\n[single player]   46 s  picture merc: top 568 size 1024x768 radar 887,661,88,44\n")


def picture(width, height, colour):
    return width, height, [bytes(colour) * width for _ in range(height)]


class StockPanelPictureTests(unittest.TestCase):
    def test_a_png_comes_back(self):
        rows = [bytes((x * 7 + y) & 255 for x in range(15)) for y in range(4)]
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "a.png"
            panels.write_png(path, 5, rows)
            self.assertEqual(panels.read_png(path), (5, 4, rows))
            path.write_bytes(b"something else")
            with self.assertRaises(SmokeFailure):
                panels.read_png(path)

    def test_every_filter_of_a_png(self):
        # Two pixels with transparency, five rows, each packed another way; all say the same.
        plain = bytes((10, 20, 30, 255, 40, 60, 80, 255))
        left = bytes((plain[i] - (plain[i - 4] if i >= 4 else 0)) & 255 for i in range(8))
        average = bytes((plain[i] - ((plain[i - 4] if i >= 4 else 0) + plain[i]) // 2) & 255 for i in range(8))
        raw = b"\x00" + plain + b"\x01" + left + b"\x02" + bytes(8) + b"\x03" + average + b"\x04" + bytes(8)

        def chunk(kind, body):
            return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "a.png"
            path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 2, 5, 8, 6, 0, 0, 0)) +
                             chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
            self.assertEqual(panels.read_png(path), (2, 5, [bytes((10, 20, 30, 40, 60, 80))] * 5))

    def test_only_the_panel_without_the_radar_counts(self):
        client, single = picture(10, 6, (9, 9, 9)), picture(10, 6, (9, 9, 9))
        self.assertEqual(panels.compare(client, single, 2, (0, 2, 5, 4))[0], 0)
        single[2][0] = bytes(30)  # above the panel
        single[2][3] = bytes((255, 0, 0)) * 5 + single[2][3][15:]  # on the radar
        self.assertEqual(panels.compare(client, single, 2, (0, 2, 5, 4))[0], 0)
        single[2][5] = single[2][5][:27] + bytes((255, 0, 0))
        share, marked = panels.compare(client, single, 2, (0, 2, 5, 4))
        self.assertEqual((share, marked[3][27:]), (1 / 20, b"\xff\x00\x00"))
        self.assertEqual(len(panels.beside(client, single, 2, marked)), 4 * 3 + 4)
        with self.assertRaises(SmokeFailure):
            panels.compare(client, picture(10, 7, (9, 9, 9)), 2, (0, 0, 0, 0))

    def test_both_pictures_must_be_taken(self):
        self.assertEqual(panels.taken(LOG)["merc"], {"top": 568, "size": [1024, 768], "radar": [887, 661, 88, 44]})
        with self.assertRaises(SmokeFailure):
            panels.taken(LOG.splitlines()[0] + "\n")


if __name__ == "__main__":
    unittest.main()
