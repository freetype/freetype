test_env = ['FREETYPE_TESTS_DATA_DIR='
            + join_paths(meson.current_source_dir(), 'data')]

###

test_issue_1063 = executable('issue-1063',
  files([ 'issue-1063/main.c' ]),
  dependencies: freetype_dep,
)

test('issue-1063',
  test_issue_1063,
  env: test_env,
  suite: 'regression')

###

varc_fonts = custom_target('varc-fonts',
  input: files(
    'data/varc-static-gvar.ttf',
    'data/varc-value-conditions.ttf',
    'data/varc-variation-store.ttf',
    'data/varc-short-cff2.otf',
  ),
  output: [
    'varc-static-hvar.ttf',
    'varc-static-vvar.ttf',
    'varc-limits.ttf',
    'varc-metrics.ttf',
    'varc-metrics.otf',
    'varc-short-loca.ttf',
  ],
  command: [python_exe, files('varc/make-fonts.py'), '@INPUT@', '@OUTPUT@'],
)

test_varc = executable('varc',
  files([ 'varc/main.c' ]),
  dependencies: freetype_dep,
)

test('varc',
  test_varc,
  env: test_env,
  depends: varc_fonts,
  args: [
    varc_fonts[0],
    varc_fonts[1],
    varc_fonts[2],
    varc_fonts[3],
    varc_fonts[4],
    varc_fonts[5],
  ],
  suite: 'regression')

###

test_outline_reverse = executable('outline-reverse',
  files([ 'outline-reverse/main.c' ]),
  dependencies: freetype_dep,
)

test('outline-reverse',
  test_outline_reverse,
  suite: 'regression')

###

issue_1469_fonts = custom_target('issue-1469-fonts',
  output: [
    'issue-1469-32764.ttf',
    'issue-1469-32765.ttf',
    'issue-1469-32766.ttf',
    'issue-1469-32767.ttf',
  ],
  command: [python_exe, files('issue-1469/make-fonts.py'), '@OUTPUT@'],
  build_by_default: true,
)

test_issue_1469 = executable('issue-1469',
  files('issue-1469/main.c'),
  dependencies: freetype_dep,
)

test('issue-1469',
  test_issue_1469,
  depends: issue_1469_fonts,
  args: [issue_1469_fonts[0], issue_1469_fonts[1],
         issue_1469_fonts[2], issue_1469_fonts[3]],
  suite: 'regression',
  # The signed-short boundary requires four ~32767-component fixtures.
  timeout: 180,
)

###

issue_1488_fonts = [
  custom_target('issue-1488-font-1000',
    output: 'issue-1488-1000.otf',
    command: [python_exe, files('issue-1488/make-fonts.py'), '@OUTPUT@', '1000'],
    build_by_default: true,
  ),
  custom_target('issue-1488-font-4000',
    output: 'issue-1488-4000.otf',
    command: [python_exe, files('issue-1488/make-fonts.py'), '@OUTPUT@', '4000'],
    build_by_default: true,
  ),
]

test_issue_1488 = executable('issue-1488',
  files('issue-1488/main.c'),
  dependencies: freetype_dep,
)

test('issue-1488',
  test_issue_1488,
  depends: issue_1488_fonts,
  args: issue_1488_fonts,
  suite: 'regression',
)

###

if harfbuzz_opt == 'YES' or harfbuzz_opt == 'dynamic'
  issue_1441_c_args = []
  if harfbuzz_opt == 'dynamic'
    issue_1441_c_args += ['-DTEST_DYNAMIC_HARFBUZZ']
  endif

  issue_1441_fonts = custom_target('issue-1441-fonts',
    output: ['issue-1441-latin.ttf', 'issue-1441-mixed.ttf'],
    command: [python_exe, files('issue-1441/make-fonts.py'), '@OUTPUT@'],
  )

  test_issue_1441 = executable('issue-1441',
    files('issue-1441/main.c'),
    dependencies: freetype_dep,
    c_args: issue_1441_c_args,
  )

  test('issue-1441',
    test_issue_1441,
    depends: issue_1441_fonts,
    args: [issue_1441_fonts[0], issue_1441_fonts[1]],
    suite: 'regression',
  )
endif

###

issue_1494_font = custom_target('issue-1494-font',
  output: 'issue-1494.otf',
  command: [python_exe, files('issue-1494/make-fonts.py'), '@OUTPUT@'],
  build_by_default: true,
)

test_issue_1494 = executable('issue-1494',
  files('issue-1494/main.c'),
  dependencies: freetype_dep,
)

test('issue-1494',
  test_issue_1494,
  depends: issue_1494_font,
  args: [issue_1494_font],
  suite: 'regression',
)

###

cff2_fdselect_fonts = custom_target('cff2-fdselect-fonts',
  output: [
    'cff2-fdselect-3.otf',
    'cff2-fdselect-4.otf',
    'cff2-fdselect-4-large.otf',
    'cff2-fdselect-4-empty.otf',
  ],
  command: [python_exe, files('cff2-fdselect/make-fonts.py'), '@OUTPUT@'],
)

test_cff2_fdselect = executable('cff2-fdselect',
  files('cff2-fdselect/main.c'),
  dependencies: freetype_dep,
)

test('cff2-fdselect',
  test_cff2_fdselect,
  depends: cff2_fdselect_fonts,
  args: [cff2_fdselect_fonts[0], cff2_fdselect_fonts[1],
         cff2_fdselect_fonts[2], cff2_fdselect_fonts[3]],
  suite: 'regression')

###

test_psblues_overflow = executable('psblues-overflow',
  files([ 'psblues-overflow/main.c' ]),
  dependencies: freetype_dep,
)

test('psblues-overflow',
  test_psblues_overflow,
  suite: 'regression')

###

extended_metrics_fonts = custom_target('extended-metrics-fonts',
  output: [
    'extended-metrics-cff2-both.otf',
    'extended-metrics-cff2-upper.otf',
    'extended-metrics-cff2-lower.otf',
    'extended-metrics-glyf-both.ttf',
    'extended-metrics-glyf-lower.ttf',
  ],
  command: [python_exe, files('extended-metrics/make-fonts.py'), '@OUTPUT@'],
)

test_extended_metrics = executable('extended-metrics',
  files('extended-metrics/main.c'),
  dependencies: freetype_dep,
)

test('extended-metrics',
  test_extended_metrics,
  depends: extended_metrics_fonts,
  args: [extended_metrics_fonts[0], extended_metrics_fonts[1],
         extended_metrics_fonts[2], extended_metrics_fonts[3],
         extended_metrics_fonts[4]],
  suite: 'regression')

# EOF

###

test_bdf_hash_collision = executable('bdf-hash-collision',
  files([ 'bdf-hash-collision/main.c' ]),
  dependencies: freetype_dep,
)

test('bdf-hash-collision',
  test_bdf_hash_collision,
  suite: 'regression',
  # Loading 16384 hash-colliding BDF property names took several
  # seconds with the old polynomial hash; it is sub-second now.
  timeout: 10,
)
