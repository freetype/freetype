#!/usr/bin/env python3
"""Construct fonts to check which metrics tables FreeType selects.

Only Python's standard library is used.  All glyphs are empty.  Lowercase
metrics tables say ascender 800, advance width 500, and advance height 1000;
uppercase ones say 900, 600, and 1100.  The last glyph's advances are larger
by 7 so that a wrong metrics count gets noticed.

    make-fonts.py CFF2-BOTH CFF2-UPPER CFF2-LOWER GLYF-BOTH GLYF-LOWER

CFF2-UPPER has 65540 glyphs, the others have 3.

This file is distributed under the FreeType project license, LICENSE.TXT.
"""

from pathlib import Path
import struct
import sys


def checksum(data):
    data += b"\0" * (-len(data) % 4)
    return sum(struct.unpack(">%dI" % (len(data) // 4), data)) & 0xFFFFFFFF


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


def make_cff2(num_glyphs):
    gsubrs = index([])
    charstrings = index([b""] * num_glyphs)

    # Top DICT: CharStrings (17) and FDArray (12 36).
    top_size = 2 * 5 + 1 + 2
    header = struct.pack(">BBBH", 2, 0, 5, top_size)
    charstrings_offset = len(header) + top_size + len(gsubrs)
    fdarray_offset = charstrings_offset + len(charstrings)
    top = (dict_int32(charstrings_offset) + bytes([17]) +
           dict_int32(fdarray_offset) + bytes([12, 36]))
    assert len(top) == top_size

    # One Font DICT with an empty Private DICT (18) at the end of the table.
    fdarray_size = len(index([dict_int32(0) * 2 + bytes([18])]))
    fdarray = index([dict_int32(0) +
                     dict_int32(fdarray_offset + fdarray_size) +
                     bytes([18])])
    return header + top + gsubrs + charstrings + fdarray


def make_metrics(num_glyphs, ascender, advance, extended):
    """A metrics header and a table with one long metric for each glyph."""
    header = struct.pack(">IhhhH", 0x10000, ascender, -200, 0, advance + 7)
    header += bytes(6) + struct.pack(">h", 1) + bytes(14)
    header += struct.pack(">I" if extended else ">H", num_glyphs)
    metrics = struct.pack(">Hh", advance, 0) * (num_glyphs - 1)
    return header, metrics + struct.pack(">Hh", advance + 7, 0)


def make_font(outlines, num_glyphs, lower, upper):
    tables = {
        b"head": struct.pack(">IIIIHHQQhhhhHHhhh", 0x10000, 0x10000, 0,
                             0x5F0F3CF5, 0, 1000, 0, 0, 0, 0, 0, 0, 0, 8, 2,
                             1, 0),
        b"post": struct.pack(">I", 0x30000) + bytes(28),
    }

    if outlines == "CFF2":
        version = 0x4F54544F
        tables[b"CFF2"] = make_cff2(num_glyphs)
        tables[b"MAXP"] = struct.pack(">I", 0x5000)
    else:
        version = 0x10000
        tables[b"GLYF"] = bytes(4)  # unused; must not have zero length
        tables[b"LOCA"] = bytes(4 * (num_glyphs + 1))
        tables[b"MAXP"] = struct.pack(">I", 0x10000)
    tables[b"MAXP"] += num_glyphs.to_bytes(3, "big")
    if outlines == "GLYF":
        tables[b"MAXP"] += bytes(26)

    if lower:
        tables[b"hhea"], tables[b"hmtx"] = make_metrics(
            num_glyphs, 800, 500, False)
        tables[b"vhea"], tables[b"vmtx"] = make_metrics(
            num_glyphs, 800, 1000, False)
    if upper:
        tables[b"HHEA"], tables[b"HMTX"] = make_metrics(
            num_glyphs, 900, 600, True)
        tables[b"VHEA"], tables[b"VMTX"] = make_metrics(
            num_glyphs, 900, 1100, True)

    count = len(tables)
    entry_selector = count.bit_length() - 1
    search_range = 16 << entry_selector
    directory = struct.pack(">IHHHH", version, count, search_range,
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
    if len(sys.argv) != 6:
        sys.exit("usage: make-fonts.py CFF2-BOTH CFF2-UPPER CFF2-LOWER"
                 " GLYF-BOTH GLYF-LOWER")
    fonts = (
        ("CFF2", 3, True, True),
        ("CFF2", 65540, False, True),
        ("CFF2", 3, True, False),
        ("GLYF", 3, True, True),
        ("GLYF", 3, True, False),
    )
    for path, font in zip(sys.argv[1:], fonts):
        Path(path).write_bytes(make_font(*font))


if __name__ == "__main__":
    main()
