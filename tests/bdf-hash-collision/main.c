/* Regression test: BDF property names that all collide under the old
 * polynomial string hash ("Aa"/"BB" two-byte blocks) must not make
 * face loading quadratic.  With 16384 such properties the old code
 * needs several seconds; the fixed code loads in well under a
 * second, which the meson test timeout enforces. */

#include <stdio.h>
#include <stdlib.h>

#include <ft2build.h>
#include FT_FREETYPE_H


int
main( void )
{
  const int  num_props = 16384;  /* 2^14 */
  const int  num_blocks = 14;

  FILE*       f;
  FT_Library  library;
  FT_Face     face;
  FT_Error    error;
  int         i, j;


  f = fopen( "bdf-hash-collision.bdf", "w" );
  if ( !f )
    return 1;

  fprintf( f, "STARTFONT 2.1\n" );
  fprintf( f, "FONT -misc-fixed-medium-r-normal--8-80-75-75-c-80-iso8859-1\n" );
  fprintf( f, "SIZE 8 75 75\n" );
  fprintf( f, "FONTBOUNDINGBOX 8 8 0 0\n" );
  fprintf( f, "STARTPROPERTIES %d\n", num_props );
  for ( i = 0; i < num_props; i++ )
  {
    fputs( "Aa", f );
    for ( j = num_blocks - 1; j >= 0; j-- )
      fputs( ( i >> j ) & 1 ? "BB" : "Aa", f );
    fputs( " \"x\"\n", f );
  }
  fprintf( f, "ENDPROPERTIES\n" );
  fprintf( f, "CHARS 1\n" );
  fprintf( f, "STARTCHAR A\nENCODING 65\nSWIDTH 500 0\nDWIDTH 8 0\n" );
  fprintf( f, "BBX 8 8 0 0\nBITMAP\nFF\nFF\nFF\nFF\nFF\nFF\nFF\nFF\n" );
  fprintf( f, "ENDCHAR\nENDFONT\n" );
  fclose( f );

  error = FT_Init_FreeType( &library );
  if ( error )
    return 1;

  error = FT_New_Face( library, "bdf-hash-collision.bdf", 0, &face );
  if ( error )
  {
    FT_Done_FreeType( library );
    return 1;
  }

  FT_Done_Face( face );
  FT_Done_FreeType( library );

  return 0;
}
