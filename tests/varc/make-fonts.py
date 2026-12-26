#!/usr/bin/env python3
"""Generate VARC test fonts using only the standard library.

Distributed under the FreeType project license, LICENSE.TXT.
"""

from pathlib import Path
import struct
import sys


def checksum(data):
    data += bytes(-len(data) % 4)
    return sum(struct.unpack(">" + "I" * (len(data) // 4), data)) & 0xFFFFFFFF


def read_tables(data):
    count, = struct.unpack_from(">H", data, 4)
    tables = {}
    for index in range(count):
        tag, _, offset, size = struct.unpack_from(">4sIII", data, 12 + 16 * index)
        tables[tag] = data[offset:offset + size]
    return tables


def make_delta_store(deltas):
    # One positive-axis region and one delta set per glyph, with implicit
    # glyph-to-delta mapping.
    count = len(deltas)
    store = struct.pack(">HIHI", 1, 12, 1, 22)
    store += struct.pack(">HHhhh", 1, 1, 0, 16384, 16384)
    store += struct.pack(">4H", count, 1, 1, 0)
    return store + struct.pack(">" + "h" * count, *deltas)


def add_vertical_metrics(tables, bearings):
    vhea = bytearray(tables[b"hhea"])
    struct.pack_into(">H", vhea, 10, 1000)  # advanceHeightMax
    struct.pack_into(">H", vhea, 34, len(bearings))
    tables[b"vhea"] = bytes(vhea)
    tables[b"vmtx"] = b"".join(struct.pack(">Hh", 1000, b) for b in bearings)


def add_metrics(tables, vertical):
    # The component sets a private axis to a nonzero coordinate.  Loading
    # its metrics must parse an item variation store without an 'fvar'.
    tables = tables.copy()
    axis_count, = struct.unpack_from(">H", tables[b"gvar"], 4)
    glyph_count, = struct.unpack_from(">H", tables[b"maxp"], 4)
    assert b"fvar" not in tables and axis_count == 1

    # The component is glyph 2.
    store = make_delta_store([25 if i == 2 else 0 for i in range(glyph_count)])
    if vertical:
        tables[b"VVAR"] = struct.pack(">HH5I", 1, 0, 24, 0, 0, 0, 0) + store
        add_vertical_metrics(tables, [0] * glyph_count)
    else:
        tables[b"HVAR"] = struct.pack(">HH4I", 1, 0, 20, 0, 0, 0) + store
    return tables


def make_limit_table():
    # Replace VARC in the value-conditions fixture.  Glyph 1 is a triangle.
    coverage = struct.pack(">6H", 1, 4, 2, 3, 4, 5)

    # Condition 0 visits eight nodes: an AND and seven true axis ranges.
    conditions = struct.pack(">IIHB", 1, 8, 3, 7)
    conditions += b"".join((24 + 8 * i).to_bytes(3, "big") for i in range(7))
    conditions += struct.pack(">HHhh", 1, 0, -16384, 16384) * 7

    # Each parent uses two copies of its child.  Only the second copy
    # reaches the limit.  The final triangle in glyph 5 has no condition.
    triangle = struct.pack(">BH", 0, 1)
    conditional = struct.pack(">HHB", 0x8080, 1, 0)  # HAVE_CONDITION
    records = [
        triangle * 8192,
        struct.pack(">BH", 0, 2) * 2,
        conditional * 4097,
        struct.pack(">BH", 0, 4) * 2 + triangle,
    ]
    offsets = [1]  # CFF2 INDEX offsets are one-based.
    for record in records:
        offsets.append(offsets[-1] + len(record))
    index = struct.pack(">IB5H", len(records), 2, *offsets) + b"".join(records)

    cond_offset = 24 + len(coverage)
    header = struct.pack(">6I", 0x10000, 24, 0, cond_offset, 0,
                         cond_offset + len(conditions))
    return header + coverage + conditions + index


def end_loca_early(tables):
    # Use the 24-bit tables, and end 'LOCA' after glyph 1, the last glyph
    # with an outline.
    tables = tables.copy()
    size = 4 if struct.unpack_from(">h", tables[b"head"], 50)[0] else 2
    tables[b"GLYF"] = tables.pop(b"glyf")
    tables[b"LOCA"] = tables.pop(b"loca")[:3 * size]
    maxp = tables.pop(b"maxp")
    tables[b"MAXP"] = maxp[:4] + b"\0" + maxp[4:]
    hhea = tables.pop(b"hhea")
    tables[b"HHEA"] = hhea[:34] + b"\0\0" + hhea[34:]
    tables[b"HMTX"] = tables.pop(b"hmtx")
    return tables


def make_font(tables):
    head = bytearray(tables[b"head"])
    struct.pack_into(">I", head, 8, 0)
    tables[b"head"] = bytes(head)
    count = len(tables)
    power = 1 << (count.bit_length() - 1)
    version = b"OTTO" if b"CFF2" in tables else b"\0\1\0\0"
    font = bytearray(struct.pack(">4s4H", version, count, power * 16,
                                 power.bit_length() - 1, count * 16 - power * 16))
    font += bytes(16 * count)
    for index, (tag, data) in enumerate(sorted(tables.items())):
        offset = len(font)
        struct.pack_into(">4sIII", font, 12 + 16 * index,
                         tag, checksum(data), offset, len(data))
        font += data + bytes(-len(data) % 4)
        if tag == b"head":
            head_offset = offset
    struct.pack_into(">I", font, head_offset + 8,
                     (0xB1B0AFBA - checksum(font)) & 0xFFFFFFFF)
    return font


if __name__ == "__main__":
    static, variable, composite, cff2 = map(Path, sys.argv[1:5])
    hvar, vvar, limits, metrics, metrics_cff2, loca = map(Path, sys.argv[5:])
    tables = read_tables(static.read_bytes())
    hvar.write_bytes(make_font(add_metrics(tables, False)))
    vvar.write_bytes(make_font(add_metrics(tables, True)))

    tables = read_tables(variable.read_bytes())
    tables[b"VARC"] = make_limit_table()
    limits.write_bytes(make_font(tables))
    loca.write_bytes(make_font(end_loca_early(tables)))

    # Glyph 1 is a triangle between y = 0 and y = 100, glyph 2 a composite of
    # it.  Both get 100 units wider along the axis, and both have their
    # vertical origin at y = 880.  Glyph 2 has no bounding box in 'glyf'.
    tables = read_tables(composite.read_bytes())
    tables[b"HVAR"] = struct.pack(">HH4I", 1, 0, 20, 0, 0, 0)
    tables[b"HVAR"] += make_delta_store([0, 100, 100])
    add_vertical_metrics(tables, [880, 780, 880])
    metrics.write_bytes(make_font(tables))

    # In 'CFF2' fonts, the bearing refers to the outline.
    tables = read_tables(cff2.read_bytes())
    add_vertical_metrics(tables, [0, 0, 0, 780])
    metrics_cff2.write_bytes(make_font(tables))
