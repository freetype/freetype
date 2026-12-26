#include <stdio.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_OUTLINE_H


typedef struct  TestFont_
{
  const char*  filename;
  FT_UInt      glyph_index;
  FT_UInt      point_count;
  FT_Pos       first_x;
  FT_Long      glyph_count;
  FT_Bool      public_axes;

} TestFont;


static int
test_font( FT_Library       library,
           const char*      testdata_dir,
           const TestFont*  test_font )
{
  FT_Face  face = NULL;
  char     filepath[FILENAME_MAX];

  int  ret = 1;


  if ( testdata_dir )
    snprintf( filepath, sizeof ( filepath ), "%s/%s",
              testdata_dir, test_font->filename );
  else
    snprintf( filepath, sizeof ( filepath ), "%s", test_font->filename );

  if ( FT_New_Face( library, filepath, 0, &face ) )
  {
    fprintf( stderr, "Could not open file: %s\n", filepath );
    goto Exit;
  }

  if ( !!FT_HAS_MULTIPLE_MASTERS( face ) != test_font->public_axes )
  {
    fprintf( stderr, "%s exposes unexpected variation axes\n",
             test_font->filename );
    goto Exit;
  }

  if ( face->num_glyphs != test_font->glyph_count )
  {
    fprintf( stderr, "Unexpected glyph count from %s\n",
             test_font->filename );
    goto Exit;
  }

  if ( FT_Load_Glyph( face, test_font->glyph_index,
                      FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING ) )
  {
    fprintf( stderr, "Could not load VARC glyph from %s\n",
             test_font->filename );
    goto Exit;
  }

  if ( face->glyph->format != FT_GLYPH_FORMAT_OUTLINE                   ||
       (FT_UInt)face->glyph->outline.n_points != test_font->point_count ||
       face->glyph->outline.points[0].x != test_font->first_x           )
  {
    fprintf( stderr, "Unexpected VARC outline from %s\n",
             test_font->filename );
    goto Exit;
  }

  if ( !test_font->public_axes )
  {
    FT_MM_Var*  master = NULL;


    if ( !FT_Get_MM_Var( face, &master ) )
    {
      fprintf( stderr, "%s exposes private VARC axes through fvar\n",
               test_font->filename );
      FT_Done_MM_Var( library, master );
      goto Exit;
    }
  }

  ret = 0;

Exit:
  FT_Done_Face( face );
  return ret;
}


static int
test_value_conditions( FT_Library   library,
                       const char*  testdata_dir )
{
  static const FT_Short  defaults[] = { 0, 1, -1, 0, 1 };
  static const FT_Short  deltas[]   = { 1, -1, 2, -1, -2 };

  static const FT_Fixed  coordinates[] =
  {
    0, 4, 0x4000L, 0x7C00L, 0x8000L, 0x8400L, 0xC000L, 0x10000L
  };

  FT_Face  face = NULL;
  char     filepath[FILENAME_MAX];

  FT_UInt  i, j, negated;
  int      ret = 1;


  snprintf( filepath, sizeof ( filepath ), "%s/varc-value-conditions.ttf",
            testdata_dir );
  if ( FT_New_Face( library, filepath, 0, &face ) )
    goto Exit;

  for ( i = 0; i < sizeof ( coordinates ) / sizeof ( coordinates[0] ); i++ )
  {
    FT_Fixed  coordinate = coordinates[i];


    if ( FT_Set_Var_Design_Coordinates( face, 1, &coordinate ) )
      goto Exit;

    for ( j = 0; j < sizeof ( defaults ) / sizeof ( defaults[0] ); j++ )
    {
      FT_Bool  positive = FT_BOOL( defaults[j] * 0x10000L +
                                  deltas[j] * coordinate > 0 );


      for ( negated = 0; negated < 2; negated++ )
      {
        FT_UInt  glyph = 2 + j * 2 + negated;
        FT_UInt  expected_points = ( positive != negated ) ? 3 : 0;


        if ( FT_Load_Glyph( face, glyph,
                            FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING ) )
          goto Exit;
        if ( (FT_UInt)face->glyph->outline.n_points != expected_points )
        {
          fprintf( stderr,
                   "VARC value condition %u at %ld rounded its sign\n",
                   glyph, coordinate );
          goto Exit;
        }
      }
    }
  }
  ret = 0;

Exit:
  FT_Done_Face( face );
  return ret;
}


static int
test_reset_without_axes( FT_Library   library,
                         const char*  testdata_dir )
{
  FT_Face  face = NULL;
  char     filepath[FILENAME_MAX];
  FT_UInt  i;
  int      ret = 1;


  /* Outer overrides TEST to 1; inner resets without HAVE_AXES. */
  snprintf( filepath, sizeof ( filepath ), "%s/varc-reset-only.ttf",
            testdata_dir );
  if ( FT_New_Face( library, filepath, 0, &face ) )
    goto Exit;

  for ( i = 0; i < 2; i++ )
  {
    FT_Fixed  coordinate = i ? 0x4000L : 0;
    FT_BBox   box;


    if ( FT_Set_Var_Design_Coordinates( face, 1, &coordinate )           ||
         FT_Load_Glyph( face, 3, FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING ) )
      goto Exit;
    FT_Outline_Get_CBox( &face->glyph->outline, &box );
    if ( box.xMin != 100 || box.xMax != ( i ? 225 : 200 ) ||
         box.yMin != 0   || box.yMax != 100               )
    {
      fprintf( stderr,
               "VARC reset without axes retained parent coordinates\n" );
      goto Exit;
    }
  }
  ret = 0;

Exit:
  FT_Done_Face( face );
  return ret;
}


static int
test_variation_store( FT_Library   library,
                      const char*  testdata_dir )
{
  FT_Face  face = NULL;
  char     filepath[FILENAME_MAX];

  FT_UInt  i;
  int      ret = 1;


  /* A triangle translated by 100, plus a TEST-axis delta of 100. */
  snprintf( filepath, sizeof ( filepath ), "%s/varc-variation-store.ttf",
            testdata_dir );
  if ( FT_New_Face( library, filepath, 0, &face ) )
    goto Exit;

  for ( i = 0; i < 3; i++ )
  {
    FT_Fixed  coordinate = (FT_Fixed)i * 0x8000L;
    FT_BBox   box;


    if ( FT_Set_Var_Design_Coordinates( face, 1, &coordinate ) ||
         FT_Load_Glyph( face, 2, FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING ) )
      goto Exit;

    FT_Outline_Get_CBox( &face->glyph->outline, &box );
    if ( box.xMin != 100 + (FT_Pos)i * 50 ||
         box.xMax != 200 + (FT_Pos)i * 50 ||
         box.yMin != 0                    ||
         box.yMax != 100                  )
    {
      fprintf( stderr, "Unexpected VARC variation-store outline\n" );
      goto Exit;
    }
  }
  ret = 0;

Exit:
  FT_Done_Face( face );
  return ret;
}


static int
test_limits( FT_Library   library,
             const char*  filename )
{
  static const struct
  {
    FT_UInt  glyph;
    FT_UInt  triangles;
  } cases[] =
  {
    { 3, 16384 - 2     },  /* two records reference composite children */
    { 5, 65536 / 8 + 1 },  /* eight nodes per condition, then a plain leaf */
    { 4, 4097          }   /* fresh counters on the same face */
  };

  FT_Face  face;
  FT_UInt  i;
  int      ret = 0;


  if ( FT_New_Face( library, filename, 0, &face ) )
    return 1;

  for ( i = 0; i < sizeof ( cases ) / sizeof ( cases[0] ); i++ )
  {
    if ( FT_Load_Glyph( face, cases[i].glyph,
                        FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING ) ||
         face->glyph->outline.n_points != 3 * cases[i].triangles )
    {
      fprintf( stderr, "Unexpected VARC outline for glyph %u in %s\n",
               cases[i].glyph, filename );
      ret = 1;
    }
  }

  FT_Done_Face( face );
  return ret;
}


static int
test_short_loca( FT_Library   library,
                 const char*  filename )
{
  /* `LOCA' ends after glyph 1; glyphs 2 to 5 are in `VARC'. */
  static const struct
  {
    FT_UInt  glyph;
    FT_UInt  points;
  } cases[] =
  {
    { 1,        3 },
    { 2, 3 * 8192 },
    { 6,        0 },
    { 11,       0 }
  };

  FT_Face  face;
  FT_UInt  i;
  int      ret = 0;


  if ( FT_New_Face( library, filename, 0, &face ) )
    return 1;

  if ( face->num_glyphs != 12 )
  {
    fprintf( stderr, "`LOCA' changed the glyph count of %s to %ld\n",
             filename, face->num_glyphs );
    ret = 1;
  }

  for ( i = 0; i < sizeof ( cases ) / sizeof ( cases[0] ); i++ )
  {
    if ( FT_Load_Glyph( face, cases[i].glyph,
                        FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING )       ||
         (FT_UInt)face->glyph->outline.n_points != cases[i].points )
    {
      fprintf( stderr, "Unexpected outline for glyph %u in %s\n",
               cases[i].glyph, filename );
      ret = 1;
    }
  }

  FT_Done_Face( face );
  return ret;
}


/* A `VARC' glyph gets its metrics like any other glyph. */
static int
test_metrics( FT_Library   library,
              const char*  filename,
              FT_UInt      glyph,
              FT_Pos       delta )
{
  FT_Face  face;
  FT_UInt  i;
  int      ret = 0;


  if ( FT_New_Face( library, filename, 0, &face ) )
  {
    fprintf( stderr, "Could not open file: %s\n", filename );
    return 1;
  }

  for ( i = 0; i < 2; i++ )
  {
    FT_Glyph_Metrics*  metrics    = &face->glyph->metrics;
    FT_Fixed           coordinate = (FT_Fixed)i * 0x10000L;


    if ( ( FT_HAS_MULTIPLE_MASTERS( face )                         &&
           FT_Set_Var_Design_Coordinates( face, 1, &coordinate ) ) ||
         FT_Load_Glyph( face, glyph,
                        FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING )    ||
         metrics->horiAdvance != 500 + (FT_Pos)i * delta           ||
         metrics->vertAdvance != 1000                              ||
         metrics->vertBearingX != metrics->horiBearingX -
                                    metrics->horiAdvance / 2       ||
         metrics->vertBearingY != 780                              )
    {
      fprintf( stderr, "Unexpected metrics for glyph %u in %s\n",
               glyph, filename );
      ret = 1;
    }
  }

  FT_Done_Face( face );
  return ret;
}


int
main( int     argc,
      char**  argv )
{
  static const TestFont  test_fonts[] =
  {
    { "varc-static-gvar.ttf",    1,  3,  50, 3, 0 },
    { "varc-static-cff2.otf",    2, 60,  36, 9, 0 },
    { "varc-short-cff2.otf",     3,  3, 600, 4, 0 },
    { "varc-null-condition.ttf", 1, 48,  86, 8, 1 }
  };

  FT_Library  library;
  const char*  testdata_dir = getenv( "FREETYPE_TESTS_DATA_DIR" );

  int      ret = 1;
  FT_UInt  i;


  if ( !testdata_dir )
    testdata_dir = "../tests/data";

  if ( FT_Init_FreeType( &library ) )
  {
    fprintf( stderr, "Could not initialize FreeType\n" );
    return ret;
  }

  ret = 0;
  for ( i = 0;
        i < sizeof ( test_fonts ) / sizeof ( test_fonts[0] );
        i++ )
    ret |= test_font( library, testdata_dir, &test_fonts[i] );

  /* Generated HVAR/VVAR fixtures retain the static gvar font's outline. */
  for ( i = 1; i <= 2 && i < (FT_UInt)argc; i++ )
  {
    TestFont  font = { NULL, 1, 3, 50, 3, 0 };


    font.filename = argv[i];
    ret |= test_font( library, NULL, &font );
  }

  if ( argc > 3 )
    ret |= test_limits( library, argv[3] );

  if ( argc > 5 )
  {
    ret |= test_metrics( library, argv[4], 1, 100 );
    ret |= test_metrics( library, argv[4], 2, 100 );
    ret |= test_metrics( library, argv[5], 3, 0 );
  }

  if ( argc > 6 )
    ret |= test_short_loca( library, argv[6] );

  ret |= test_reset_without_axes( library, testdata_dir );
  ret |= test_value_conditions( library, testdata_dir );
  ret |= test_variation_store( library, testdata_dir );

  FT_Done_FreeType( library );
  return ret;
}


/* EOF */
