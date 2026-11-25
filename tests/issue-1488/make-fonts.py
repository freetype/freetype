#!/usr/bin/env python3
"""Construct a variable CFF2 font for the unhinted-blend regression.

Only Python's standard library is used.  Glyph 1, mapped from `H', is a
rectangle whose corners move along a `wght' axis from 100 (default) to 900:
from (110,100)-(190,800) to (139,93)-(307,723).  The blend is exact in
quarters of a font unit at wght 300 and in halves at wght 500, the font's
one named instance.  The optional second argument sets the units per EM.

    make-fonts.py OUTPUT [UNITS_PER_EM]

This file is distributed under the FreeType project license, LICENSE.TXT.
"""

from pathlib import Path
import struct
import sys


def checksum(data):
    data += b"\0" * (-len(data) % 4)
    return sum(struct.unpack(">%dI" % (len(data) // 4), data)) & 0xFFFFFFFF


def cff_int(value):
    """A charstring or DICT integer, always in the 16-bit form."""
    return struct.pack(">Bh", 28, value)


def dict_int32(value):
    """A DICT integer in the 32-bit form, so that offsets keep their size."""
    return struct.pack(">Bi", 29, value)


def index(items):
    """A CFF2 INDEX: 32-bit count, then offsets of size 4."""
    if not items:
        return struct.pack(">I", 0)
    offsets = [1]
    for item in items:
        offsets.append(offsets[-1] + len(item))
    data = struct.pack(">IB", len(items), 4)
    data += b"".join(struct.pack(">I", o) for o in offsets)
    return data + b"".join(items)


def charstring_h():
    """The rectangle, each argument blended with one region (wght 100-900).

    Default master: (110,100) (110,800) (190,800) (190,100).
    Bold master: (139,93) (139,723) (307,723) (307,93).
    """
    BLEND, RMOVETO, HLINETO, VLINETO = 16, 21, 6, 7
    ops = bytearray()
    # rmoveto 110 100, deltas 29 -7
    ops += cff_int(110) + cff_int(100) + cff_int(29) + cff_int(-7)
    ops += cff_int(2) + bytes([BLEND, RMOVETO])
    # vlineto 700, delta -70
    ops += cff_int(700) + cff_int(-70) + cff_int(1) + bytes([BLEND, VLINETO])
    # hlineto 80, delta 88
    ops += cff_int(80) + cff_int(88) + cff_int(1) + bytes([BLEND, HLINETO])
    # vlineto -700, delta 70
    ops += cff_int(-700) + cff_int(70) + cff_int(1) + bytes([BLEND, VLINETO])
    return bytes(ops)


def item_variation_store():
    """One region, peaking at the axis maximum; one data set, no items."""
    region_list = struct.pack(">HH3h", 1, 1, 0, 0x4000, 0x4000)
    data = struct.pack(">HHHH", 0, 0, 1, 0)
    header_size = 2 + 4 + 2 + 4
    store = struct.pack(">HIHI", 1, header_size, 1,
                        header_size + len(region_list))
    return store + region_list + data


def make_cff2():
    private = b""
    font_dict = dict_int32(len(private)) + dict_int32(0) + bytes([18])
    charstrings = index([b"", charstring_h()])
    vstore = item_variation_store()
    vstore = struct.pack(">H", len(vstore)) + vstore
    gsubrs = index([])

    # Top DICT: CharStrings (17), VarStore (24), FDArray (12 36), with
    # 32-bit offsets filled in once the layout is known.
    top_size = 3 * 5 + 1 + 1 + 2
    header = struct.pack(">BBBH", 2, 0, 5, top_size)
    start = len(header) + top_size + len(gsubrs)
    vstore_offset = start
    charstrings_offset = vstore_offset + len(vstore)
    fdarray_offset = charstrings_offset + len(charstrings)
    fdarray = index([font_dict])
    private_offset = fdarray_offset + len(fdarray)
    font_dict = (dict_int32(len(private)) + dict_int32(private_offset) +
                 bytes([18]))
    fdarray = index([font_dict])

    top = (dict_int32(charstrings_offset) + bytes([17]) +
           dict_int32(vstore_offset) + bytes([24]) +
           dict_int32(fdarray_offset) + bytes([12, 36]))
    assert len(top) == top_size
    return header + top + gsubrs + vstore + charstrings + fdarray + private


def make_name():
    names = [(1, "Blend Test"), (2, "Regular"), (4, "Blend Test Regular"),
             (6, "BlendTest-Regular"), (256, "Weight"), (257, "Medium")]
    records = b""
    strings = b""
    for name_id, text in names:
        encoded = text.encode("utf-16-be")
        records += struct.pack(">6H", 3, 1, 0x409, name_id, len(encoded),
                               len(strings))
        strings += encoded
    header = struct.pack(">3H", 0, len(names), 6 + 12 * len(names))
    return header + records + strings


def make_font(upem):
    head = struct.pack(">IIIIHHQQhhhhHHhhh", 0x10000, 0x10000, 0, 0x5F0F3CF5,
                       0, upem, 0, 0, 0, 0, 0, 0, 0, 8, 2, 0, 0)
    hhea = bytearray(36)
    struct.pack_into(">IhhhH", hhea, 0, 0x10000, 800, -200, 0, 500)
    struct.pack_into(">h", hhea, 18, 1)  # caretSlopeRise
    struct.pack_into(">H", hhea, 34, 2)  # numberOfHMetrics
    hmtx = struct.pack(">HhHh", 500, 0, 500, 110)
    maxp = struct.pack(">IH", 0x5000, 2)
    # Format 4: `H' -> glyph 1, and the terminal segment.
    cmap4 = struct.pack(">7H", 4, 32, 0, 4, 4, 1, 0)
    cmap4 += struct.pack(">5H2h2H", 72, 0xFFFF, 0, 72, 0xFFFF, -71, 1, 0, 0)
    cmap = struct.pack(">HHHHI", 0, 1, 3, 1, 12) + cmap4
    post = struct.pack(">IIhhIIIII", 0x30000, 0, 0, 0, 1, 0, 0, 0, 0)
    fvar = struct.pack(">8H", 1, 0, 16, 2, 1, 20, 1, 8)
    fvar += struct.pack(">4siiiHH", b"wght", 100 << 16, 100 << 16, 900 << 16,
                        0, 256)
    fvar += struct.pack(">HHi", 257, 0, 500 << 16)

    tables = {
        b"CFF2": make_cff2(),
        b"cmap": cmap,
        b"fvar": fvar,
        b"head": head,
        b"hhea": bytes(hhea),
        b"hmtx": hmtx,
        b"maxp": maxp,
        b"name": make_name(),
        b"post": post,
    }

    count = len(tables)
    entry_selector = count.bit_length() - 1
    search_range = 16 << entry_selector
    directory = struct.pack(">IHHHH", 0x4F54544F, count, search_range,
                            entry_selector, count * 16 - search_range)
    offset = 12 + 16 * count
    body = b""
    records = b""
    for tag in sorted(tables):
        data = tables[tag]
        records += struct.pack(">4sIII", tag, checksum(data), offset,
                               len(data))
        padded = data + b"\0" * (-len(data) % 4)
        body += padded
        offset += len(padded)
    font = bytearray(directory + records + body)

    # head.checkSumAdjustment
    head_offset = font.index(b"head") + 8
    head_start = struct.unpack(">I", font[head_offset:head_offset + 4])[0]
    struct.pack_into(">I", font, head_start + 8,
                     (0xB1B0AFBA - checksum(bytes(font))) & 0xFFFFFFFF)
    return bytes(font)


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit("usage: make-fonts.py OUTPUT [UNITS_PER_EM]")
    upem = int(sys.argv[2]) if len(sys.argv) == 3 else 1000
    Path(sys.argv[1]).write_bytes(make_font(upem))


if __name__ == "__main__":
    main()
