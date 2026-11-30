#!/usr/bin/env python3
"""Construct a synthetic OpenType/CFF font for issue #1494.

Only Python's standard library is used.  The generated `OTTO' font exercises
dynamic `CF2_HintMapRec::edge' allocation, growth, deep-copy (`firstHintMap'),
`cntrmask' (`counterHintMap'), zero-hint paths, and the `CF2_MAX_HINT_EDGES'
(192) boundary:

  - `A' (GID 1): 20 `hstemhm' + 4 `vstemhm' stems (40 horizontal edges),
    `cntrmask', and 3 contours with distinct `hintmask' bit patterns.
  - `B' (GID 2): 96 `hstemhm' stems (192 horizontal edges = CF2_MAX_HINT_EDGES),
    `cntrmask', and 2 contours switching from a subset mask to all 96 stems.
  - `C' (GID 3): 0 stems across 2 contours (zero-edge copy path).
  - `D' (GID 4): 97 `hstemhm' stems (exceeds CF2_MAX_HINTS = 96).

This file is distributed under the FreeType project license, LICENSE.TXT.
"""

from pathlib import Path
import struct
import sys


# Type 2 charstring operators.
OP_HLINETO = 6
OP_VLINETO = 7
OP_ENDCHAR = 14
OP_HSTEMHM = 18
OP_HINTMASK = 19
OP_CNTRMASK = 20
OP_RMOVETO = 21
OP_VSTEMHM = 23


def checksum(data):
    padded = data + b"\0" * (-len(data) % 4)
    return sum(struct.unpack(">%dI" % (len(padded) // 4), padded)) & 0xFFFFFFFF


def cff_int(value):
    """Encode a 16-bit integer for CFF DICT or Type 2 charstring."""
    return struct.pack(">Bh", 28, value)


def dict_int32(value):
    """Encode a fixed-width 32-bit integer for CFF DICT offsets."""
    return struct.pack(">Bi", 29, value)


def cff_index(items):
    """Encode a CFF 1.0 INDEX (16-bit count, 32-bit offsets)."""
    if not items:
        return struct.pack(">H", 0)
    offsets = [1]
    for item in items:
        offsets.append(offsets[-1] + len(item))
    out = bytearray(struct.pack(">HB", len(items), 4))
    for off in offsets:
        out += struct.pack(">I", off)
    for item in items:
        out += item
    return bytes(out)


def emit_stem_batches(op, count, base=10, step=10, width=4, batch_size=16):
    """Emit non-overlapping stem pairs in batches of <= 16 pairs (32 args).

    Note that FreeType's `cf2_doStems' resets its delta accumulator to 0 on
    each operator invocation, so every batch starts with an absolute coordinate
    from 0 followed by relative deltas within that batch.
    """
    out = bytearray()
    for start in range(0, count, batch_size):
        chunk = min(batch_size, count - start)
        first_lo = base + start * step
        out += cff_int(first_lo) + cff_int(width)
        for _ in range(1, chunk):
            out += cff_int(step - width) + cff_int(width)
        out.append(op)
    return bytes(out)


def mask_bytes(total_stems, enabled_indices):
    nbytes = (total_stems + 7) // 8
    buf = bytearray(nbytes)
    for idx in enabled_indices:
        if 0 <= idx < total_stems:
            buf[idx >> 3] |= 0x80 >> (idx & 7)
    return bytes(buf)


def rect_contour(dx, dy, w, h):
    return (
        cff_int(dx)
        + cff_int(dy)
        + bytes([OP_RMOVETO])
        + cff_int(w)
        + bytes([OP_HLINETO])
        + cff_int(h)
        + bytes([OP_VLINETO])
        + cff_int(-w)
        + bytes([OP_HLINETO])
    )


def glyph_notdef():
    return bytes([OP_ENDCHAR])


def glyph_a():
    # 20 hstems (40 edges, grows 8 -> 24 -> 56) + 4 vstems = 24 stems.
    hstems = 20
    vstems = 4
    total = hstems + vstems
    cs = bytearray()
    cs += emit_stem_batches(OP_HSTEMHM, hstems, base=20, step=30, width=10)
    cs += emit_stem_batches(OP_VSTEMHM, vstems, base=50, step=100, width=20)
    # Counter mask locking even-numbered hstems.
    cs.append(OP_CNTRMASK)
    cs += mask_bytes(total, list(range(0, hstems, 2)))
    # Contour 1: first 12 hstems + all vstems (24 edges -> >8 initial alloc).
    cs.append(OP_HINTMASK)
    cs += mask_bytes(total, list(range(0, 12)) + list(range(hstems, total)))
    cs += rect_contour(50, 20, 120, 300)
    # Contour 2: switch hintmask to upper 14 hstems (28 edges).
    cs.append(OP_HINTMASK)
    cs += mask_bytes(total, list(range(6, hstems)) + list(range(hstems, total)))
    cs += rect_contour(150, 160, 120, 300)
    # Contour 3: enable all 20 hstems (40 edges).
    cs.append(OP_HINTMASK)
    cs += mask_bytes(total, list(range(total)))
    cs += rect_contour(-100, -100, 80, 180)
    cs.append(OP_ENDCHAR)
    return bytes(cs)


def glyph_b():
    # 96 hstems = 192 edges (CF2_MAX_HINT_EDGES: grows 8->24->56->120->192).
    hstems = 96
    cs = bytearray()
    cs += emit_stem_batches(OP_HSTEMHM, hstems, base=8, step=10, width=4)
    # Counter mask across all 96 hstems (exercises 192 edges in counterHintMap).
    cs.append(OP_CNTRMASK)
    cs += mask_bytes(hstems, list(range(hstems)))
    # Contour 1: 30 hstems (60 edges, copied into firstHintMap).
    cs.append(OP_HINTMASK)
    cs += mask_bytes(hstems, list(range(0, 90, 3)))
    cs += rect_contour(40, 8, 200, 400)
    # Contour 2: all 96 hstems active (192 edges in glyphPath.hintMap).
    cs.append(OP_HINTMASK)
    cs += mask_bytes(hstems, list(range(hstems)))
    cs += rect_contour(160, 100, 180, 500)
    cs.append(OP_ENDCHAR)
    return bytes(cs)


def glyph_c():
    # Zero stems across two contours (tests empty CF2_ArrStack copy/finalize).
    cs = bytearray()
    cs += rect_contour(40, 40, 160, 400)
    cs += rect_contour(140, 80, 160, 320)
    cs.append(OP_ENDCHAR)
    return bytes(cs)


def glyph_d():
    # 97 hstems (> CF2_MAX_HINTS = 96) without explicit hintmask.
    cs = bytearray()
    cs += emit_stem_batches(OP_HSTEMHM, 97, base=8, step=10, width=4)
    cs += rect_contour(40, 8, 200, 600)
    cs.append(OP_ENDCHAR)
    return bytes(cs)


def build_cff_table():
    header = bytes([1, 0, 4, 4])
    name_idx = cff_index([b"Issue1494CFF"])
    string_idx = cff_index([])
    gsubr_idx = cff_index([])
    charstrings_idx = cff_index(
        [glyph_notdef(), glyph_a(), glyph_b(), glyph_c(), glyph_d()]
    )

    # Private DICT: BlueValues [-15 0 700 715], StdHW 10, StdVW 20,
    # defaultWidthX 500, nominalWidthX 500.
    private_dict = (
        cff_int(-15)
        + cff_int(15)
        + cff_int(700)
        + cff_int(15)
        + bytes([6])
        + cff_int(10)
        + bytes([10])
        + cff_int(20)
        + bytes([11])
        + cff_int(500)
        + bytes([20])
        + cff_int(500)
        + bytes([21])
    )

    def make_top_dict(cs_offset, priv_offset):
        # charset 0 (ISOAdobe), CharStrings offset, Private (size, offset).
        return (
            cff_int(0)
            + bytes([15])
            + dict_int32(cs_offset)
            + bytes([17])
            + dict_int32(len(private_dict))
            + dict_int32(priv_offset)
            + bytes([18])
        )

    dummy_top_idx = cff_index([make_top_dict(0, 0)])
    cs_offset = (
        len(header)
        + len(name_idx)
        + len(dummy_top_idx)
        + len(string_idx)
        + len(gsubr_idx)
    )
    priv_offset = cs_offset + len(charstrings_idx)
    top_idx = cff_index([make_top_dict(cs_offset, priv_offset)])
    assert len(top_idx) == len(dummy_top_idx)

    return (
        header
        + name_idx
        + top_idx
        + string_idx
        + gsubr_idx
        + charstrings_idx
        + private_dict
    )


def build_otf():
    num_glyphs = 5
    head = struct.pack(
        ">IIIIHHQQhhhhHHhhh",
        0x00010000,
        0x00010000,
        0,
        0x5F0F3CF5,
        0,
        1000,
        0,
        0,
        0,
        -20,
        500,
        980,
        0,
        8,
        2,
        0,
        0,
    )
    hhea = bytearray(36)
    struct.pack_into(">IhhhH", hhea, 0, 0x00010000, 800, -200, 0, 500)
    struct.pack_into(">h", hhea, 18, 1)
    struct.pack_into(">H", hhea, 34, num_glyphs)
    maxp = struct.pack(">IH", 0x00005000, num_glyphs)
    hmtx = struct.pack(">Hh", 500, 0) * num_glyphs

    # Format 4 cmap: 'A'..'D' (65..68) -> GIDs 1..4.
    cmap4 = struct.pack(">7H", 4, 32, 0, 4, 4, 1, 0)
    cmap4 += struct.pack(">5H2h2H", 68, 65535, 0, 65, 65535, -64, 1, 0, 0)
    cmap = struct.pack(">HHHHI", 0, 1, 3, 1, 12) + cmap4

    names = [
        (1, "Issue 1494 Test"),
        (2, "Regular"),
        (4, "Issue 1494 Test Regular"),
        (6, "Issue1494CFF"),
    ]
    records, strings = bytearray(), bytearray()
    for name_id, value in names:
        encoded = value.encode("utf-16-be")
        records += struct.pack(
            ">6H", 3, 1, 0x0409, name_id, len(encoded), len(strings)
        )
        strings += encoded
    name = (
        struct.pack(">3H", 0, len(names), 6 + len(records)) + records + strings
    )
    post = struct.pack(">I", 0x00030000) + bytes(28)

    tables = {
        b"CFF ": build_cff_table(),
        b"cmap": cmap,
        b"head": head,
        b"hhea": bytes(hhea),
        b"hmtx": hmtx,
        b"maxp": maxp,
        b"name": name,
        b"post": post,
    }

    count = len(tables)
    power = 1 << (count.bit_length() - 1)
    font = bytearray(
        struct.pack(
            ">4s4H",
            b"OTTO",
            count,
            power * 16,
            power.bit_length() - 1,
            count * 16 - power * 16,
        )
    )
    font += bytes(16 * count)
    head_offset = None
    for idx, (tag, data) in enumerate(sorted(tables.items())):
        offset = len(font)
        struct.pack_into(
            ">4sIII", font, 12 + 16 * idx, tag, checksum(data), offset, len(data)
        )
        font += data + bytes(-len(data) % 4)
        if tag == b"head":
            head_offset = offset
    struct.pack_into(
        ">I", font, head_offset + 8, (0xB1B0AFBA - checksum(font)) & 0xFFFFFFFF
    )
    assert checksum(font) == 0xB1B0AFBA
    return bytes(font)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: make-fonts.py OUTPUT")
    out_path = Path(sys.argv[1])
    out_path.write_bytes(build_otf())
