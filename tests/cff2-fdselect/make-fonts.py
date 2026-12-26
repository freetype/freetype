#!/usr/bin/env python3
"""Construct CFF2 fonts to check the 'FDSelect' formats 3 and 4.

Only Python's standard library is used.  All glyphs have the same charstring,
which calls local subroutine 0.  This subroutine draws a square whose size is
100, 200, or 300 units, depending on the Font DICT of the glyph.

    make-fonts.py FORMAT-3 FORMAT-4 FORMAT-4-LARGE FORMAT-4-EMPTY

FORMAT-4-LARGE has 65540 glyphs, the others have 6.  FORMAT-4-EMPTY is
invalid since it has no ranges.  `main.c' contains the expected values.

This file is distributed under the FreeType project license, LICENSE.TXT.
"""

from pathlib import Path
import struct
import sys


SMALL = (6, [(0, 0), (1, 2), (3, 1), (5, 0)])
LARGE = (65540, [(0, 0), (2, 1), (65535, 2), (65536, 0), (65539, 1)])
EMPTY = (6, [])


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
    data += struct.pack(">%dI" % len(offsets), *offsets)
    return data + b"".join(items)


def square(size):
    HLINETO, RMOVETO = 6, 21
    return (cff_int(0) + cff_int(0) + bytes([RMOVETO]) + cff_int(size) +
            cff_int(size) + cff_int(-size) + bytes([HLINETO]))


def make_fdselect(fmt, num_glyphs, ranges):
    if fmt == 3:
        data = struct.pack(">BH", 3, len(ranges))
        data += b"".join(struct.pack(">HB", *r) for r in ranges)
        return data + struct.pack(">H", num_glyphs)
    data = struct.pack(">BI", 4, len(ranges))
    data += b"".join(struct.pack(">IH", *r) for r in ranges)
    return data + struct.pack(">I", num_glyphs)


def make_cff2(fmt, num_glyphs, ranges):
    CALLSUBR = 10
    gsubrs = index([])
    # The bias is 107 for a small number of subroutines.
    charstrings = index([cff_int(-107) + bytes([CALLSUBR])] * num_glyphs)
    fdselect = make_fdselect(fmt, num_glyphs, ranges)

    # Private DICTs, each followed by its local subroutines (19).
    private = cff_int(4) + bytes([19])
    assert len(private) == 4
    privates = [private + index([square(size)]) for size in (100, 200, 300)]

    # Top DICT: CharStrings (17), FDArray (12 36), FDSelect (12 37).
    top_size = 3 * 5 + 1 + 2 + 2
    header = struct.pack(">BBBH", 2, 0, 5, top_size)
    charstrings_offset = len(header) + top_size + len(gsubrs)
    fdselect_offset = charstrings_offset + len(charstrings)
    fdarray_offset = fdselect_offset + len(fdselect)
    top = (dict_int32(charstrings_offset) + bytes([17]) +
           dict_int32(fdarray_offset) + bytes([12, 36]) +
           dict_int32(fdselect_offset) + bytes([12, 37]))
    assert len(top) == top_size

    # Font DICTs: size and offset of the Private DICT (18).
    def make_fdarray(offset):
        dicts = []
        for data in privates:
            dicts.append(dict_int32(len(private)) + dict_int32(offset) +
                         bytes([18]))
            offset += len(data)
        return index(dicts)

    fdarray = make_fdarray(fdarray_offset + len(make_fdarray(0)))
    return (header + top + gsubrs + charstrings + fdselect + fdarray +
            b"".join(privates))


def make_font(fmt, num_glyphs, ranges):
    header = struct.pack(">IhhhH", 0x10000, 800, -200, 0, 500)
    header += bytes(6) + struct.pack(">h", 1) + bytes(14)
    tables = {
        b"CFF2": make_cff2(fmt, num_glyphs, ranges),
        b"MAXP": struct.pack(">I", 0x5000) + num_glyphs.to_bytes(3, "big"),
        b"head": struct.pack(">IIIIHHQQhhhhHHhhh", 0x10000, 0x10000, 0,
                             0x5F0F3CF5, 0, 1000, 0, 0, 0, 0, 300, 300, 0, 8,
                             2, 0, 0),
        b"hhea": header + struct.pack(">H", 1),
        b"hmtx": struct.pack(">Hh", 500, 0) + bytes(2 * (num_glyphs - 1)),
        b"post": struct.pack(">I", 0x30000) + bytes(28),
    }

    count = len(tables)
    entry_selector = count.bit_length() - 1
    search_range = 16 << entry_selector
    directory = struct.pack(">4sHHHH", b"OTTO", count, search_range,
                            entry_selector, count * 16 - search_range)
    offset = 12 + 16 * count
    body = b""
    records = b""
    for tag in sorted(tables):
        data = tables[tag]
        records += struct.pack(">4sIII", tag, checksum(data), offset,
                               len(data))
        if tag == b"head":
            head_offset = offset
        body += data + b"\0" * (-len(data) % 4)
        offset = 12 + 16 * count + len(body)

    font = bytearray(directory + records + body)
    struct.pack_into(">I", font, head_offset + 8,
                     (0xB1B0AFBA - checksum(bytes(font))) & 0xFFFFFFFF)
    return bytes(font)


def main():
    if len(sys.argv) != 5:
        sys.exit("usage: make-fonts.py FORMAT-3 FORMAT-4 FORMAT-4-LARGE"
                 " FORMAT-4-EMPTY")
    fonts = ((3, *SMALL), (4, *SMALL), (4, *LARGE), (4, *EMPTY))
    for path, font in zip(sys.argv[1:], fonts):
        Path(path).write_bytes(make_font(*font))


if __name__ == "__main__":
    main()
