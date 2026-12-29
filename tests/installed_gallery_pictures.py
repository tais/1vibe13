"""Pictures for the gallery with the standard library only: read the game's PNG screenshots, set two side by
side under a small label, write the result."""
from itertools import accumulate
import struct
import zlib

SIGNATURE = b"\x89PNG\r\n\x1a\n"
GAP = 8                                 # dark columns between the two pictures
LABEL = 20                              # rows above them for the text
BACKGROUND, TEXT = b"\x18\x18\x18", b"\xf0\xe0\x90"

# Five columns by seven rows a letter, each row's bits from left to right.
FONT = {
    "A": "0e11111f111111", "B": "1e11111e11111e", "C": "0e11101010110e", "D": "1e11111111111e", "E": "1f10101e10101f",
    "F": "1f10101e101010", "G": "0e11101713110f", "H": "1111111f111111", "I": "0e04040404040e", "J": "0702020202120c",
    "K": "11121418141211", "L": "1010101010101f", "M": "111b1515111111", "N": "11191513111111", "O": "0e11111111110e",
    "P": "1e11111e101010", "Q": "0e11111115120d", "R": "1e11111e141211", "S": "0f10100e01011e", "T": "1f040404040404",
    "U": "1111111111110e", "V": "11111111110a04", "W": "11111115151b11", "X": "11110a040a1111", "Y": "11110a04040404",
    "Z": "1f01020408101f", "0": "0e11131519110e", "1": "040c040404040e", "2": "0e11010204081f", "3": "1f02040201110e",
    "4": "02060a121f0202", "5": "1f101e0101110e", "6": "0608101e11110e", "7": "1f010204080808", "8": "0e11110e11110e",
    "9": "0e11110f01020c", "-": "0000001f000000", "_": "0000000000001f", ".": "00000000000c0c", ":": "000c0c000c0c00",
    "/": "00010204081000", " ": "00000000000000",
}


def complete(data):
    """The file is whole: it ends with PNG's last chunk."""
    return data.startswith(SIGNATURE) and data[-8:-4] == b"IEND"


def _unfiltered(kind, row, above, step):
    """One row of bytes as they were before PNG's filter; `step` bytes are one pixel."""
    if kind == 0:
        return row
    if kind == 1:
        result = bytearray(len(row))
        for channel in range(step):
            result[channel::step] = bytes(accumulate(row[channel::step], lambda left, value: (left + value) & 255))
        return bytes(result)
    if kind == 2:
        return bytes([(value + up) & 255 for value, up in zip(row, above)])
    result = bytearray(row)
    if kind == 3:
        for index, value in enumerate(row):
            left = result[index - step] if index >= step else 0
            result[index] = (value + ((left + above[index]) >> 1)) & 255
        return bytes(result)
    if kind != 4:
        raise ValueError(f"unknown PNG filter {kind}")
    for index, value in enumerate(row):
        left, corner = (result[index - step], above[index - step]) if index >= step else (0, 0)
        up = above[index]
        to_left, to_up, to_corner = abs(up - corner), abs(left - corner), abs(left + up - 2 * corner)
        nearest = left if to_left <= to_up and to_left <= to_corner else up if to_up <= to_corner else corner
        result[index] = (value + nearest) & 255
    return bytes(result)


def read_png(data):
    """(width, height, rows of RGB bytes) of an 8-bit picture that is not interlaced."""
    if not complete(data):
        raise ValueError("not a whole PNG file")
    at, header, palette, packed = len(SIGNATURE), None, b"", []
    while at < len(data):
        length, name = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + length]
        if name == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif name == b"PLTE":
            palette = body
        elif name == b"IDAT":
            packed.append(body)
        at += length + 12
    if header is None or header[2] != 8 or header[6] != 0 or header[3] not in (0, 2, 3, 4, 6):
        raise ValueError(f"a kind of PNG the gallery does not read: {header}")
    width, height, kind = header[0], header[1], header[3]
    step = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind]
    raw, line = zlib.decompress(b"".join(packed)), width * step
    if len(raw) != (line + 1) * height:
        raise ValueError("a PNG with rows missing")
    rows, above = [], bytes(line)
    for y in range(height):
        start = y * (line + 1)
        above = _unfiltered(raw[start], raw[start + 1:start + 1 + line], above, step)
        rows.append(_as_rgb(above, kind, palette))
    return width, height, rows


def _as_rgb(row, kind, palette):
    if kind == 2:
        return row
    result = bytearray(len(row) // {0: 1, 3: 1, 4: 2, 6: 4}[kind] * 3)
    for channel in range(3):
        if kind == 6:
            result[channel::3] = row[channel::4]
        elif kind == 3:
            result[channel::3] = bytes(palette[value * 3 + channel] for value in row)
        else:
            result[channel::3] = row[::1 if kind == 0 else 2]
    return bytes(result)


def write_png(width, height, rows):
    """The bytes of a PNG file with these rows of RGB bytes."""
    if len(rows) != height or any(len(row) != width * 3 for row in rows):
        raise ValueError("the rows do not fit the size")

    def chunk(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

    return (SIGNATURE + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(b"".join(b"\0" + row for row in rows), 6)) + chunk(b"IEND", b""))


def label_rows(width, text, scale=2):
    """LABEL rows of RGB with the text in the gallery's own letters; what does not fit is left out."""
    rows = [bytearray(BACKGROUND * width) for _ in range(LABEL)]
    top = (LABEL - 7 * scale) // 2
    for index, letter in enumerate(text.upper()):
        left = 6 + index * 6 * scale
        if left + 5 * scale > width:
            break
        glyph = bytes.fromhex(FONT.get(letter, FONT["-"]))
        for y in range(7 * scale):
            for x in range(5 * scale):
                if glyph[y // scale] >> (4 - x // scale) & 1:
                    rows[top + y][(left + x) * 3:(left + x) * 3 + 3] = TEXT
    return [bytes(row) for row in rows]


def side_by_side(left, right, left_label, right_label):
    """Two pictures (as read_png gives them) beside each other, each under its label. Either may be None."""
    if left is None and right is None:
        raise ValueError("no picture at all")
    shapes = [picture[:2] if picture else (left or right)[:2] for picture in (left, right)]
    height = max(shape[1] for shape in shapes)
    halves = []
    for picture, (width, _), text in zip((left, right), shapes, (left_label, right_label)):
        rows = label_rows(width, text) + (picture[2] if picture else [])
        rows += [BACKGROUND * width] * (LABEL + height - len(rows))
        halves.append(rows)
    gap = BACKGROUND * GAP
    return (shapes[0][0] + GAP + shapes[1][0], LABEL + height, [a + gap + b for a, b in zip(*halves)])
