"""The picture gallery without a game: its pictures, its scenes and how it goes on after a failure."""
import contextlib
import io
from pathlib import Path
import struct
import tempfile
import unittest
import zlib

import full_engine_coop_installed_gallery as gallery
import installed_gallery_pictures as pictures


def filtered(kind, row, above, step):
    """A row as an encoder writes it with PNG's filter `kind`."""
    result = bytearray()
    for index, value in enumerate(row):
        left = row[index - step] if index >= step else 0
        up = above[index]
        corner = above[index - step] if index >= step else 0
        guess = left + up - corner
        nearest = min((left, up, corner), key=lambda one: abs(guess - one))
        result.append((value - (0, left, up, (left + up) // 2, nearest)[kind]) & 255)
    return bytes(result)


def png(width, height, colour, rows, kinds, palette=b""):
    def chunk(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

    step = {2: 3, 3: 1, 6: 4}[colour]
    packed, above = b"", bytes(width * step)
    for row, kind in zip(rows, kinds):
        packed += bytes([kind]) + filtered(kind, row, above, step)
        above = row
    data = zlib.compress(packed)
    return (pictures.SIGNATURE + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, colour, 0, 0, 0)) +
            (chunk(b"PLTE", palette) if palette else b"") +
            chunk(b"IDAT", data[:7]) + chunk(b"IDAT", data[7:]) + chunk(b"IEND", b""))


class Pictures(unittest.TestCase):
    def test_every_filter_is_read(self):
        rows = [bytes((x * 37 + y * 91 + x * y * 13) & 255 for x in range(7 * 3)) for y in range(5)]
        for kinds in ((0, 1, 2, 3, 4), (4, 3, 2, 1, 0), (1, 4, 4, 3, 3)):
            with self.subTest(kinds=kinds):
                self.assertEqual(pictures.read_png(png(7, 5, 2, rows, kinds)), (7, 5, rows))

    def test_alpha_and_palette_become_plain_colours(self):
        row = bytes([1, 2, 3, 255, 9, 8, 7, 0])
        self.assertEqual(pictures.read_png(png(2, 1, 6, [row], [4]))[2], [bytes([1, 2, 3, 9, 8, 7])])
        self.assertEqual(pictures.read_png(png(3, 1, 3, [bytes([1, 0, 1])], [1], b"abcdef"))[2], [b"defabcdef"])

    def test_what_is_written_reads_the_same(self):
        rows = [bytes(range(30)), bytes(range(30, 60))]
        self.assertEqual(pictures.read_png(pictures.write_png(10, 2, rows)), (10, 2, rows))
        with self.assertRaises(ValueError):
            pictures.write_png(10, 3, rows)

    def test_half_a_file_is_no_picture(self):
        whole = pictures.write_png(1, 1, [b"abc"])
        self.assertTrue(pictures.complete(whole))
        for part in (whole[:-1], whole[4:], b""):
            self.assertFalse(pictures.complete(part))
            with self.assertRaises(ValueError):
                pictures.read_png(part)

    def test_two_pictures_stand_beside_each_other(self):
        left, right = (40, 3, [b"\1\2\3" * 40] * 3), (50, 5, [b"\4\5\6" * 50] * 5)
        width, height, rows = pictures.side_by_side(left, right, "a", "b")
        self.assertEqual((width, height), (40 + pictures.GAP + 50, pictures.LABEL + 5))
        self.assertTrue(all(len(row) == width * 3 for row in rows))
        first, last = rows[pictures.LABEL], rows[-1]
        self.assertEqual((first[:3], first[-3:]), (b"\1\2\3", b"\4\5\6"))
        self.assertEqual((last[:3], last[-3:]), (pictures.BACKGROUND, b"\4\5\6"))

    def test_a_missing_side_leaves_its_place_empty(self):
        only = (8, 2, [b"\1\1\1" * 8] * 2)
        width, height, rows = pictures.side_by_side(None, only, "", "")
        self.assertEqual((width, height, len(rows)), (16 + pictures.GAP, pictures.LABEL + 2, pictures.LABEL + 2))
        self.assertEqual(rows[-1][:24], pictures.BACKGROUND * 8)
        with self.assertRaises(ValueError):
            pictures.side_by_side(None, None, "", "")

    def test_the_label_is_written_and_cut_at_the_edge(self):
        self.assertTrue(all(len(bytes.fromhex(glyph)) == 7 for glyph in pictures.FONT.values()))
        rows = pictures.label_rows(60, "a very long name")
        self.assertEqual({len(row) for row in rows}, {180})
        self.assertEqual(len(rows), pictures.LABEL)
        self.assertIn(pictures.TEXT, b"".join(rows))
        self.assertNotIn(pictures.TEXT, b"".join(pictures.label_rows(60, " ")))


class Scenes(unittest.TestCase):
    def test_all_or_the_chosen_ones_in_their_order(self):
        self.assertEqual(gallery.chosen_scenes(""), list(gallery.SCENES))
        self.assertEqual(gallery.chosen_scenes("travel, door,battle_team"), ["battle_team", "door", "travel"])
        for wrong in ("doors", "door,nothing", ","):
            with self.subTest(wrong=wrong), self.assertRaises(ValueError):
                gallery.chosen_scenes(wrong)

    def test_each_place_is_reached_once_and_forward(self):
        places = [place for place, _, _ in gallery.SCENES.values()]
        order = ["battle", "quiet", "map", "laptop", "shop", "prebattle"]
        self.assertEqual(places, sorted(places, key=order.index))
        self.assertTrue(all(about for _, about, _ in gallery.SCENES.values()))

    def test_arguments(self):
        args = gallery.parse_arguments(["--out", "x", "--scene", "door", "--side", "coop", "--resolution", "1280x720"])
        self.assertEqual((args.scenes, args.sides, gallery.RESOLUTIONS[args.resolution]), (["door"], ("coop",), 4))
        self.assertEqual(gallery.parse_arguments(["--out", "x"]).sides, ("single", "coop"))
        for wrong in ([], ["--out", "x", "--scene", "doors"], ["--out", "x", "--side", "left"],
                      ["--out", "x", "--timeout-seconds", "5"]):
            with self.subTest(wrong=wrong), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                gallery.parse_arguments(wrong)

    def test_the_shared_start_lies_over_the_installed_options(self):
        text = gallery.with_options("[vfs_config]\nPROFILES = SlfLibs, Vanilla, v113, UserProf\n\n[PROFILE_v113]\nNAME = v1.13\n")
        self.assertIn("PROFILES = SlfLibs, Vanilla, v113, Gallery, UserProf\n", text)
        self.assertIn("[PROFILE_Gallery]\n", text)
        self.assertIn("[LOC_gallery_dir]\nTYPE = DIRECTORY\nPATH = Gallery\n", text)
        with self.assertRaises(gallery.SmokeFailure):
            gallery.with_options("[vfs_config]\n")

    def test_what_stock_says_and_what_the_picture_says(self):
        look = {"door_menu": True, "pickup_menu": False, "screen": "options", "laptop": ""}
        self.assertTrue(gallery.shows(look, "door_menu"))
        self.assertTrue(gallery.shows(look, "screen=options"))
        for thing in ("pickup_menu", "screen=save", "laptop=mail", "unknown"):
            self.assertFalse(gallery.shows(look, thing))
        still = gallery.still_cells(["aa", "bb", "cc"], ["aa", "b0", "cc"])
        self.assertEqual(still, {0: "aa", 2: "cc"})
        self.assertEqual(gallery.changed_cells(still, ["aa", "xx", "dd"]), 1)


class Pretend:
    """A side without a game: some scenes and places cannot be reached."""
    kind = "coop"

    def __init__(self, out, broken=(), closed=()):
        self.out, self.broken, self.closed, self.log = out, broken, closed, []

    def go(self, place):
        self.log.append(f"go {place}")
        if place in self.closed:
            raise gallery.SceneFailure("no way there")

    def ready(self, place):
        self.log.append(f"ready {place}")

    def picture(self, name):
        self.log.append(f"picture {name}")

    def words_over(self):
        pass

    def recover(self):
        self.log.append("recover")


class GoingOn(unittest.TestCase):
    def setUp(self):
        self.kept = dict(gallery.SCENES)
        gallery.SCENES.clear()

        def plain(side):
            yield
            side.log.append("closed")

        def broken(side):
            raise gallery.SceneFailure("nothing came up")
            yield

        def stuck(side):
            yield
            raise gallery.SceneFailure("stays open")

        gallery.SCENES.update(one=("here", "a", plain), two=("here", "b", broken), three=("here", "c", stuck),
                              four=("there", "d", plain))

    def tearDown(self):
        gallery.SCENES.clear()
        gallery.SCENES.update(self.kept)

    def play(self, **how):
        side = Pretend(Path("."), **how)
        with contextlib.redirect_stdout(io.StringIO()):
            return gallery.play(side, list(gallery.SCENES)), side.log

    def test_a_failed_scene_is_named_and_the_others_go_on(self):
        told, log = self.play()
        self.assertEqual(told, {"one": "", "two": "nothing came up", "three": "", "four": ""})
        self.assertEqual(log, ["go here", "ready here", "picture one", "closed", "ready here", "picture two", "recover",
                               "ready here", "picture three", "recover", "go there", "ready there", "picture four",
                               "closed"])

    def test_a_place_that_is_not_reached_fails_only_its_scenes(self):
        told, _ = self.play(closed=("here",))
        self.assertEqual([bool(told[name]) for name in ("one", "two", "three", "four")], [True, True, True, False])
        self.assertIn("here: no way there", told["one"])

    def test_one_line_a_scene(self):
        self.assertEqual(gallery.summary(["one", "two"], {"single": {"one": "", "two": ""}, "coop": {"one": "", "two": "gone"}}),
                         ["one: single ok; coop ok", "two: single ok; coop FAILED: gone"])

    def test_a_side_alone_is_put_beside_the_earlier_picture(self):
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            self.assertFalse(gallery.join_pictures(out, "one", set()))
            (out / "one-single.png").write_bytes(pictures.write_png(4, 1, [b"abcd" * 3]))
            self.assertTrue(gallery.join_pictures(out, "one", set()))
            (out / "one-coop.png").write_bytes(pictures.write_png(4, 1, [b"efgh" * 3]))
            self.assertTrue(gallery.join_pictures(out, "one", set()))
            width, _, rows = pictures.read_png((out / "one-both.png").read_bytes())
            self.assertEqual((width, rows[-1][:12], rows[-1][-12:]), (8 + pictures.GAP, b"abcd" * 3, b"efgh" * 3))


if __name__ == "__main__":
    unittest.main()
