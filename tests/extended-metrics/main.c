/* Check that 'HHEA', 'HMTX', 'VHEA', and 'VMTX' take precedence over their
 * lowercase counterparts independently of the outline format.
 * Distributed under the FreeType project license, LICENSE.TXT.
 */

#include <stdio.h>

#include <ft2build.h>
#include FT_FREETYPE_H


typedef struct  Case_
{
  const char*  name;
  FT_Long      num_glyphs;
  FT_Short     ascender;
  FT_Pos       width;
  FT_Pos       height;

} Case;


static int
check_glyph( FT_Face      face,
             const Case*  c,
             FT_UInt      gindex,
             FT_Pos       delta )
{
  FT_Glyph_Metrics*  metrics = &face->glyph->metrics;
  FT_Error           error;


  error = FT_Load_Glyph( face, gindex, FT_LOAD_NO_SCALE );
  if ( error )
  {
    fprintf( stderr, "%s: loading glyph %u failed: %d\n",
             c->name, gindex, error );
    return 1;
  }

  if ( metrics->horiAdvance != c->width + delta  ||
       metrics->vertAdvance != c->height + delta )
  {
    fprintf( stderr,
             "%s: glyph %u has advances %ld and %ld, expected %ld and %ld\n",
             c->name, gindex,
             metrics->horiAdvance, metrics->vertAdvance,
             c->width + delta, c->height + delta );
    return 1;
  }

  return 0;
}


static int
check_font( FT_Library   library,
            const char*  path,
            const Case*  c )
{
  FT_Face   face;
  FT_Error  error;
  int       failures = 0;


  error = FT_New_Face( library, path, 0, &face );
  if ( error )
  {
    fprintf( stderr, "%s: opening the font failed: %d\n", c->name, error );
    return 1;
  }

  if ( face->num_glyphs != c->num_glyphs ||
       face->ascender != c->ascender     ||
       !FT_HAS_VERTICAL( face )          )
  {
    fprintf( stderr,
             "%s: %ld glyphs, ascender %d, vertical %d;"
             " expected %ld, %d, 1\n",
             c->name,
             face->num_glyphs, face->ascender, !!FT_HAS_VERTICAL( face ),
             c->num_glyphs, c->ascender );
    failures = 1;
  }

  failures |= check_glyph( face, c, 0, 0 );
  failures |= check_glyph( face, c, (FT_UInt)c->num_glyphs - 2, 0 );
  failures |= check_glyph( face, c, (FT_UInt)c->num_glyphs - 1, 7 );

  FT_Done_Face( face );
  return failures;
}


int
main( int     argc,
      char**  argv )
{
  static const Case  cases[] =
  {
    { "CFF2, both cases",         3, 900, 600, 1100 },
    { "CFF2, uppercase only", 65540, 900, 600, 1100 },
    { "CFF2, lowercase only",     3, 800, 500, 1000 },
    { "GLYF, both cases",         3, 900, 600, 1100 },
    { "GLYF, lowercase only",     3, 800, 500, 1000 }
  };

  const int   num_cases = (int)( sizeof ( cases ) / sizeof ( cases[0] ) );
  FT_Library  library;
  int         failures = 0;
  int         i;


  if ( argc != num_cases + 1 )
  {
    fprintf( stderr, "usage: extended-metrics FONT...\n" );
    return 2;
  }

  if ( FT_Init_FreeType( &library ) )
    return 1;

  for ( i = 0; i < num_cases; i++ )
    failures |= check_font( library, argv[i + 1], &cases[i] );

  FT_Done_FreeType( library );
  return failures;
}

/* EOF */
