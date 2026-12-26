/* Check the Font DICT selection in 'CFF2' fonts with 'FDSelect' formats 3
 * and 4, the latter also with more than 65536 glyphs.
 * Distributed under the FreeType project license, LICENSE.TXT.
 */

#include <stdio.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H


typedef struct  Glyph_
{
  FT_UInt  gindex;
  FT_Pos   size;

} Glyph;


/* The order makes the lookups go back and forth between ranges. */
static const Glyph  small_font[] =
{
  { 5, 100 }, { 0, 100 }, { 2, 300 }, { 1, 300 }, { 4, 200 }, { 3, 200 },
  { 5, 100 }
};

static const Glyph  large_font[] =
{
  { 65539, 200 }, {     0, 100 }, { 65538, 100 }, {     1, 100 },
  { 65536, 100 }, { 65535, 300 }, { 65534, 200 }, {     2, 200 },
  { 30000, 200 }, { 65537, 100 }, { 65539, 200 }
};


static int
check_font( FT_Library    library,
            const char*   path,
            const Glyph*  glyphs,
            size_t        num_glyphs )
{
  FT_Face   face;
  FT_Error  error;
  int       failures = 0;
  size_t    i;


  error = FT_New_Face( library, path, 0, &face );
  if ( error )
  {
    fprintf( stderr, "%s: opening the font failed: %d\n", path, error );
    return 1;
  }

  for ( i = 0; i < num_glyphs; i++ )
  {
    FT_BBox  bbox;


    error = FT_Load_Glyph( face, glyphs[i].gindex, FT_LOAD_NO_SCALE );
    if ( error )
    {
      fprintf( stderr, "%s: loading glyph %u failed: %d\n",
               path, glyphs[i].gindex, error );
      failures = 1;
      continue;
    }

    FT_Outline_Get_CBox( &face->glyph->outline, &bbox );
    if ( bbox.xMax != glyphs[i].size || bbox.yMax != glyphs[i].size )
    {
      fprintf( stderr, "%s: glyph %u has size %ldx%ld, expected %ld\n",
               path, glyphs[i].gindex, bbox.xMax, bbox.yMax,
               glyphs[i].size );
      failures = 1;
    }
  }

  FT_Done_Face( face );
  return failures;
}


int
main( int     argc,
      char**  argv )
{
  FT_Library  library;
  FT_Face     face;
  int         failures = 0;


  if ( argc != 5 )
  {
    fprintf( stderr, "usage: cff2-fdselect FORMAT-3 FORMAT-4"
                     " FORMAT-4-LARGE FORMAT-4-EMPTY\n" );
    return 2;
  }

  if ( FT_Init_FreeType( &library ) )
    return 1;

  failures |= check_font( library, argv[1], small_font,
                          sizeof ( small_font ) / sizeof ( small_font[0] ) );
  failures |= check_font( library, argv[2], small_font,
                          sizeof ( small_font ) / sizeof ( small_font[0] ) );
  failures |= check_font( library, argv[3], large_font,
                          sizeof ( large_font ) / sizeof ( large_font[0] ) );

  if ( !FT_New_Face( library, argv[4], 0, &face ) )
  {
    fprintf( stderr, "%s: a table without ranges was accepted\n", argv[4] );
    FT_Done_Face( face );
    failures = 1;
  }

  FT_Done_FreeType( library );
  return failures;
}

/* EOF */
