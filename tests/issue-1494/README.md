# Dynamic `CF2_HintMapRec::edge` regression test

This test covers issue #1494, where `CF2_HintMapRec::edge` in
`src/psaux/pshints.h` was converted from a fixed 192-element stack array
into a dynamic `CF2_ArrStackRec`.

`make-fonts.py` uses only Python's standard library to build an OpenType/CFF
(`OTTO`) font with four test glyphs:

- `A`: 20 `hstemhm` and 4 `vstemhm` hints (40 horizontal edges, growing past
  the initial 8-edge capacity), `cntrmask`, and 3 contours with distinct
  `hintmask` bit patterns.
- `B`: 96 `hstemhm` hints (`CF2_MAX_HINT_EDGES` = 192 horizontal edges),
  `cntrmask`, and 2 contours switching from a 30-stem mask (`firstHintMap`
  deep copy) to all 96 stems.
- `C`: 0 stem hints across 2 contours (empty `CF2_ArrStack` copy/finalize).
- `D`: 97 `hstemhm` hints (exceeding `CF2_MAX_HINTS` = 96; verifies clean
  rejection without leaking memory).

`main.c` initializes FreeType with a custom `FT_MemoryRec_` allocator,
verifies hinted and unhinted loading at 24 and 200 ppem, injects deterministic
out-of-memory failures at every allocation step during `FT_Load_Char`, checks
post-OOM recovery on the same `FT_Face`, and asserts zero leaked blocks after
`FT_Done_Library`.

From the source root:

```sh
meson setup out -Dtests=enabled
meson test -C out issue-1494
```

These source files and their synthetic generated data are provided under the
FreeType project license, `LICENSE.TXT`.
