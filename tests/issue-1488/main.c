/* Regression for issue #1488: unhinted CFF2 outlines keep the fractions
 * of their blended coordinates.
 * Distributed under the FreeType project license, LICENSE.TXT.
 */

#include <stdio.h>
#include <stdlib.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_DRIVER_H
#include FT_MODULE_H
#include FT_MULTIPLE_MASTERS_H


/* The rectangle's corners in 26.6 font units, as the outline gives them */
/* when loaded unhinted at one pixel per font unit.                      */
static const FT_Pos  default_points[8] =
{
  110 * 64, 100 * 64,  110 * 64, 800 * 64,
  190 * 64, 800 * 64,  190 * 64, 100 * 64
};

static const FT_Pos  wght_300_points[8] =  /* 117.25, 98.25, ... */
{
  7504, 6288,  7504, 49968,
  14032, 49968,  14032, 6288
};

static const FT_Pos  wght_500_points[8] =  /* 124.5, 96.5, ... */
{
  7968, 6176,  7968, 48736,
  15904, 48736,  15904, 6176
};


static int
check_glyph( FT_Face        face,
             const char*    label,
             const FT_Pos*  expected )
{
  FT_Error     error;
  FT_Outline*  outline;
  int          i;


  error = FT_Load_Char( face, 'H',
                        FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP );
  if ( error )
  {
    fprintf( stderr, "%s: glyph load failed: %d\n", label, error );
    return 1;
  }

  outline = &face->glyph->outline;
  if ( outline->n_points != 4 )
  {
    fprintf( stderr, "%s: expected 4 points, got %d\n",
             label, outline->n_points );
    return 1;
  }

  for ( i = 0; i < 4; i++ )
  {
    if ( outline->points[i].x != expected[2 * i]     ||
         outline->points[i].y != expected[2 * i + 1] )
    {
      fprintf( stderr, "%s: point %d is (%ld, %ld), expected (%ld, %ld)\n",
               label, i,
               (long)outline->points[i].x, (long)outline->points[i].y,
               (long)expected[2 * i], (long)expected[2 * i + 1] );
      return 1;
    }
  }

  printf( "PASS %s\n", label );
  return 0;
}


static int
test_font( FT_Library   library,
           const char*  filename )
{
  FT_Face   face     = NULL;
  FT_Face   instance = NULL;
  FT_Fixed  coordinate;
  FT_Error  error;
  int       failures = 0;


  error = FT_New_Face( library, filename, 0, &face );
  if ( error )
  {
    fprintf( stderr, "%s: face open failed: %d\n", filename, error );
    return 1;
  }

  if ( !FT_HAS_MULTIPLE_MASTERS( face ) )
  {
    printf( "SKIP %s: no variation support\n", filename );
    FT_Done_Face( face );
    return -1;
  }

  /* One pixel per font unit. */
  error = FT_Set_Char_Size( face, (FT_F26Dot6)face->units_per_EM * 64, 0,
                            72, 72 );
  if ( error )
  {
    fprintf( stderr, "%s: size failed: %d\n", filename, error );
    failures++;
    goto Exit;
  }

  /* The default instance, without a call to the variation API. */
  failures += check_glyph( face, "default instance", default_points );

  coordinate = 300L << 16;
  error      = FT_Set_Var_Design_Coordinates( face, 1, &coordinate );
  if ( error )
  {
    fprintf( stderr, "%s: wght 300 failed: %d\n", filename, error );
    failures++;
  }
  else
    failures += check_glyph( face, "wght 300", wght_300_points );

  /* The named instance, wght 500. */
  error = FT_New_Face( library, filename, 1L << 16, &instance );
  if ( error )
  {
    fprintf( stderr, "%s: named instance open failed: %d\n",
             filename, error );
    failures++;
    goto Exit;
  }

  error = FT_Set_Char_Size( instance,
                            (FT_F26Dot6)instance->units_per_EM * 64, 0,
                            72, 72 );
  if ( error )
  {
    fprintf( stderr, "%s: size failed: %d\n", filename, error );
    failures++;
  }
  else
    failures += check_glyph( instance, "named instance (wght 500)",
                             wght_500_points );

Exit:
  FT_Done_Face( instance );
  FT_Done_Face( face );
  return failures;
}


int
main( int     argc,
      char**  argv )
{
  FT_Library  library;
  FT_Error    error;
  FT_Bool     no_stem_darkening = 1;
  int         failures          = 0;
  int         skipped           = 0;
  int         i;


  if ( argc < 2 )
  {
    fprintf( stderr, "usage: %s FONT...\n", argv[0] );
    return 2;
  }

  error = FT_Init_FreeType( &library );
  if ( error )
  {
    fprintf( stderr, "library init failed: %d\n", error );
    return 1;
  }

  /* Stem darkening, which `FREETYPE_PROPERTIES' can turn on, */
  /* moves the points; the expected ones are without it.      */
  error = FT_Property_Set( library, "cff", "no-stem-darkening",
                           &no_stem_darkening );
  if ( error )
  {
    fprintf( stderr, "property setting failed: %d\n", error );
    FT_Done_FreeType( library );
    return 1;
  }

  for ( i = 1; i < argc; i++ )
  {
    int  result;


    printf( "%s\n", argv[i] );
    result = test_font( library, argv[i] );
    if ( result < 0 )
      skipped++;
    else
      failures += result;
  }

  FT_Done_FreeType( library );
  if ( failures )
    return 1;
  return skipped == argc - 1 ? 77 : 0;  /* 77 tells Meson to skip */
}
