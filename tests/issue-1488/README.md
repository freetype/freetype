# Unhinted CFF2 blend regression

This test covers issue #1488.  Loaded with `FT_LOAD_NO_HINTING` at a
named instance or a variation, a CFF2 glyph's outline kept only whole
font units: the CFF engine rendered an unhinted glyph at a scale of
1/64, so that its 26.6 points were font units, and
`ps_builder_add_point` cut the blended coordinates to integers before
`cff_slot_load` scaled them.  It now keeps 26.6 font units there, as
TrueType glyphs do since #839.

`make-fonts.py` uses only Python's standard library.  It creates a
variable CFF2 font with one glyph, a rectangle whose corners move along a
`wght` axis from 100 (the default) to 900.  The blend is exact in quarters
of a font unit at wght 300 and in halves at wght 500, which is the font's
one named instance, so the expected points do not depend on how the blend
is rounded.  The build makes the font at 1000 and at 4000 units per EM;
the latter is above the engine's 2000 ppem limit at one pixel per font
unit, so its glyphs are rendered at half a pixel per font unit.

The C driver turns stem darkening off, loads the glyph unhinted at one
pixel per font unit, and checks its four points exactly: at the default
instance (without calling the variation API), at wght 300, and at the
named instance.  Before the fix the last two come out in whole units;
the default instance is the control, which has whole units either way.
Without variation support the test is skipped.

From the source root:

```sh
meson setup out -Dtests=enabled
meson test -C out issue-1488
```

A single font can also be run as:

```sh
out/tests/issue-1488 out/tests/issue-1488-1000.otf
```

These source files and their synthetic generated data are provided under
the FreeType project license, `LICENSE.TXT`.
