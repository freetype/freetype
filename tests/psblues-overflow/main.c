/* Regression for signed integer overflow in Adobe CFF blue-zone
 * initialization and capture (`src/psaux/psblues.c`).
 * Distributed under the FreeType project license, LICENSE.TXT.
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H


typedef struct  ByteBuf_
{
  unsigned char  data[4096];
  size_t         len;

} ByteBuf;


static void
buf_u8( ByteBuf*  b,
        uint8_t   v )
{
  assert( b->len + 1 <= sizeof ( b->data ) );
  b->data[b->len++] = v;
}


static void
buf_u16( ByteBuf*  b,
         uint16_t  v )
{
  buf_u8( b, (uint8_t)( v >> 8 ) );
  buf_u8( b, (uint8_t)( v & 0xFF ) );
}


static void
buf_bytes( ByteBuf*     b,
           const void*  src,
           size_t       n )
{
  assert( b->len + n <= sizeof ( b->data ) );
  if ( n > 0 )
  {
    memcpy( b->data + b->len, src, n );
    b->len += n;
  }
}


static void
cff_dict_int16( ByteBuf*  b,
                int16_t   v )
{
  buf_u8( b, 28 );
  buf_u8( b, (uint8_t)( (uint16_t)v >> 8 ) );
  buf_u8( b, (uint8_t)( (uint16_t)v & 0xFF ) );
}


static void
cff_dict_int32( ByteBuf*  b,
                int32_t   v )
{
  buf_u8( b, 29 );
  buf_u8( b, (uint8_t)( (uint32_t)v >> 24 ) );
  buf_u8( b, (uint8_t)( (uint32_t)v >> 16 ) );
  buf_u8( b, (uint8_t)( (uint32_t)v >> 8 ) );
  buf_u8( b, (uint8_t)( (uint32_t)v & 0xFF ) );
}


static void
cff_cs_int( ByteBuf*  b,
            int32_t   v )
{
  if ( v >= -107 && v <= 107 )
    buf_u8( b, (uint8_t)( v + 139 ) );
  else
    cff_dict_int16( b, (int16_t)v );
}


static void
cff_index_empty( ByteBuf*  b )
{
  buf_u16( b, 0 );
}


static void
cff_index_one( ByteBuf*              b,
               const unsigned char*  item,
               size_t                len )
{
  buf_u16( b, 1 );
  buf_u8( b, 2 );
  buf_u16( b, 1 );
  buf_u16( b, (uint16_t)( 1 + len ) );
  buf_bytes( b, item, len );
}


static void
cff_index_two( ByteBuf*              b,
               const unsigned char*  item0,
               size_t                len0,
               const unsigned char*  item1,
               size_t                len1 )
{
  buf_u16( b, 2 );
  buf_u8( b, 2 );
  buf_u16( b, 1 );
  buf_u16( b, (uint16_t)( 1 + len0 ) );
  buf_u16( b, (uint16_t)( 1 + len0 + len1 ) );
  buf_bytes( b, item0, len0 );
  buf_bytes( b, item1, len1 );
}


static size_t
build_minimal_cff( unsigned char*        out,
                   size_t                out_cap,
                   const unsigned char*  top_extra,
                   size_t                top_extra_len,
                   const unsigned char*  priv,
                   size_t                priv_len,
                   const unsigned char*  glyph1,
                   size_t                glyph1_len )
{
  ByteBuf  header    = { { 0 }, 0 };
  ByteBuf  name_idx  = { { 0 }, 0 };
  ByteBuf  str_idx   = { { 0 }, 0 };
  ByteBuf  gsubr_idx = { { 0 }, 0 };
  ByteBuf  cs_idx    = { { 0 }, 0 };
  ByteBuf  top_dummy = { { 0 }, 0 };
  ByteBuf  top_real  = { { 0 }, 0 };
  ByteBuf  top_idx_d = { { 0 }, 0 };
  ByteBuf  top_idx_r = { { 0 }, 0 };
  ByteBuf  full      = { { 0 }, 0 };

  const unsigned char  notdef[] = { 14 }; /* endchar */
  const unsigned char  name[]   = "PSBluesTest";

  size_t  cs_off;
  size_t  priv_off;


  /* CFF header: major=1, minor=0, hdrSize=4, offSize=4 */
  buf_u8( &header, 1 );
  buf_u8( &header, 0 );
  buf_u8( &header, 4 );
  buf_u8( &header, 4 );

  cff_index_one( &name_idx, name, sizeof ( name ) - 1 );
  cff_index_empty( &str_idx );
  cff_index_empty( &gsubr_idx );
  cff_index_two( &cs_idx, notdef, sizeof ( notdef ), glyph1, glyph1_len );

  /* Fixed-size 5-byte int32 operands keep Top DICT size invariant. */
  buf_bytes( &top_dummy, top_extra, top_extra_len );
  cff_dict_int32( &top_dummy, 0 );
  buf_u8( &top_dummy, 17 ); /* CharStrings */
  cff_dict_int32( &top_dummy, (int32_t)priv_len );
  cff_dict_int32( &top_dummy, 0 );
  buf_u8( &top_dummy, 18 ); /* Private */
  cff_index_one( &top_idx_d, top_dummy.data, top_dummy.len );

  cs_off = header.len + name_idx.len + top_idx_d.len +
           str_idx.len + gsubr_idx.len;
  priv_off = cs_off + cs_idx.len;

  buf_bytes( &top_real, top_extra, top_extra_len );
  cff_dict_int32( &top_real, (int32_t)cs_off );
  buf_u8( &top_real, 17 );
  cff_dict_int32( &top_real, (int32_t)priv_len );
  cff_dict_int32( &top_real, (int32_t)priv_off );
  buf_u8( &top_real, 18 );
  cff_index_one( &top_idx_r, top_real.data, top_real.len );
  assert( top_idx_r.len == top_idx_d.len );

  buf_bytes( &full, header.data, header.len );
  buf_bytes( &full, name_idx.data, name_idx.len );
  buf_bytes( &full, top_idx_r.data, top_idx_r.len );
  buf_bytes( &full, str_idx.data, str_idx.len );
  buf_bytes( &full, gsubr_idx.data, gsubr_idx.len );
  buf_bytes( &full, cs_idx.data, cs_idx.len );
  buf_bytes( &full, priv, priv_len );

  assert( full.len <= out_cap );
  memcpy( out, full.data, full.len );
  return full.len;
}


static void
build_rect_charstring_at( ByteBuf*  g,
                          int       with_hstem,
                          int32_t   stem_y,
                          int32_t   stem_dy,
                          int32_t   y0,
                          int32_t   height )
{
  if ( with_hstem )
  {
    cff_cs_int( g, stem_y );
    cff_cs_int( g, stem_dy );
    buf_u8( g, 1 ); /* hstem */
  }
  cff_cs_int( g, 100 );
  cff_cs_int( g, y0 );
  buf_u8( g, 21 ); /* rmoveto */
  cff_cs_int( g, 200 );
  buf_u8( g, 6 );  /* hlineto */
  cff_cs_int( g, height );
  buf_u8( g, 7 );  /* vlineto */
  cff_cs_int( g, -200 );
  buf_u8( g, 6 );
  cff_cs_int( g, -height );
  buf_u8( g, 7 );
  buf_u8( g, 14 ); /* endchar */
}


static void
build_rect_charstring( ByteBuf*  g,
                       int       with_hstem,
                       int32_t   stem_y,
                       int32_t   stem_dy )
{
  build_rect_charstring_at( g, with_hstem, stem_y, stem_dy, 0, 700 );
}


static int
load_cff_glyph( const unsigned char*  font,
                size_t                flen,
                int                   darken,
                const FT_Int*         darken_params,
                FT_F26Dot6            char_w,
                FT_F26Dot6            char_h,
                FT_UInt               px_size,
                FT_Vector*            out_pts,
                short                 out_cap,
                short*                out_npts,
                short*                out_ncontours )
{
  FT_Library  lib  = NULL;
  FT_Face     face = NULL;
  FT_Error    err;
  FT_Bool     no_dark;


  err = FT_Init_FreeType( &lib );
  if ( err != 0 )
  {
    fprintf( stderr, "FT_Init_FreeType failed: %d\n", err );
    return 1;
  }

  no_dark = darken ? 0 : 1;
  err = FT_Property_Set( lib, "cff", "no-stem-darkening", &no_dark );
  if ( err != 0 )
  {
    fprintf( stderr, "FT_Property_Set(no-stem-darkening) failed: %d\n", err );
    FT_Done_FreeType( lib );
    return 1;
  }

  if ( darken_params != NULL )
  {
    err = FT_Property_Set( lib, "cff", "darkening-parameters",
                           darken_params );
    if ( err != 0 )
    {
      fprintf( stderr, "FT_Property_Set(darkening-parameters) failed: %d\n",
               err );
      FT_Done_FreeType( lib );
      return 1;
    }
  }

  err = FT_New_Memory_Face( lib, font, (FT_Long)flen, 0, &face );
  if ( err != 0 )
  {
    fprintf( stderr, "FT_New_Memory_Face failed: %d\n", err );
    FT_Done_FreeType( lib );
    return 1;
  }

  if ( px_size > 0 )
    err = FT_Set_Pixel_Sizes( face, px_size, px_size );
  else
    err = FT_Set_Char_Size( face, char_w, char_h, 72, 72 );
  if ( err != 0 )
  {
    fprintf( stderr, "size setup failed: %d\n", err );
    FT_Done_Face( face );
    FT_Done_FreeType( lib );
    return 1;
  }

  err = FT_Load_Glyph( face, 1, FT_LOAD_DEFAULT );
  if ( err != 0 )
  {
    fprintf( stderr, "FT_Load_Glyph failed: %d\n", err );
    FT_Done_Face( face );
    FT_Done_FreeType( lib );
    return 1;
  }

  if ( face->glyph->format != FT_GLYPH_FORMAT_OUTLINE )
  {
    fprintf( stderr, "unexpected glyph format: 0x%x\n",
             (unsigned)face->glyph->format );
    FT_Done_Face( face );
    FT_Done_FreeType( lib );
    return 1;
  }

  if ( out_ncontours != NULL )
    *out_ncontours = face->glyph->outline.n_contours;
  if ( out_npts != NULL )
    *out_npts = face->glyph->outline.n_points;
  if ( out_pts != NULL &&
       face->glyph->outline.n_points > 0 &&
       face->glyph->outline.n_points <= out_cap )
    memcpy( out_pts,
            face->glyph->outline.points,
            (size_t)face->glyph->outline.n_points * sizeof ( FT_Vector ) );

  FT_Done_Face( face );
  FT_Done_FreeType( lib );
  return 0;
}


/* Benign control: normal BlueValues, OtherBlues, FamilyBlues,
 * FamilyOtherBlues with darkening both off and on, across boost and
 * overshoot-enforcement sizes.
 */
static int
test_valid_normal_blues( void )
{
  unsigned char  font[4096];
  size_t         flen;
  ByteBuf        priv = { { 0 }, 0 };
  ByteBuf        g1   = { { 0 }, 0 };
  FT_Vector      pts_off[16];
  FT_Vector      pts_on[16];
  FT_Vector      pts_repeat[16];
  short          npts_off = 0, npts_on = 0, npts_rep = 0, ncontours = 0;
  const FT_Int   custom_params[8] = { 566, 300, 1000, 200, 1500, 100, 2000, 0 };


  build_rect_charstring( &g1, 1, 690, 20 );

  /* BlueValues [-15, 0, 700, 715] */
  cff_dict_int16( &priv, -15 );
  cff_dict_int16( &priv, 15 );
  cff_dict_int16( &priv, 700 );
  cff_dict_int16( &priv, 15 );
  buf_u8( &priv, 6 );

  /* OtherBlues [-250, -240] */
  cff_dict_int16( &priv, -250 );
  cff_dict_int16( &priv, 10 );
  buf_u8( &priv, 7 );

  /* FamilyBlues [-15, 0, 700, 715] */
  cff_dict_int16( &priv, -15 );
  cff_dict_int16( &priv, 15 );
  cff_dict_int16( &priv, 700 );
  cff_dict_int16( &priv, 15 );
  buf_u8( &priv, 8 );

  /* FamilyOtherBlues [-250, -240] */
  cff_dict_int16( &priv, -250 );
  cff_dict_int16( &priv, 10 );
  buf_u8( &priv, 9 );

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv.data, priv.len, g1.data, g1.len );

  /* Small size (12ppem, boost path active when darkening is off). */
  if ( load_cff_glyph( font, flen, 0, NULL, 0, 0, 12,
                       pts_off, 16, &npts_off, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts_off == 4 );

  if ( load_cff_glyph( font, flen, 1, NULL, 0, 0, 12,
                       pts_on, 16, &npts_on, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts_on >= 4 && npts_on <= 16 );

  if ( load_cff_glyph( font, flen, 1, NULL, 0, 0, 12,
                       pts_repeat, 16, &npts_rep, &ncontours ) != 0 )
    return 1;
  if ( npts_on != npts_rep ||
       memcmp( pts_on, pts_repeat,
               (size_t)npts_on * sizeof ( FT_Vector ) ) != 0 )
  {
    fprintf( stderr, "test_valid_normal_blues: reload mismatch\n" );
    return 1;
  }

  /* Stem darkening changes outline geometry relative to non-darkened. */
  if ( npts_off == npts_on &&
       memcmp( pts_off, pts_on,
               (size_t)npts_off * sizeof ( FT_Vector ) ) == 0 )
  {
    fprintf( stderr, "test_valid_normal_blues: expected darkening delta\n" );
    return 1;
  }

  /* Large size (48ppem, overshoot-enforcement path active) + custom params. */
  if ( load_cff_glyph( font, flen, 1, custom_params, 0, 0, 48,
                       pts_repeat, 16, &npts_rep, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts_rep >= 4 && npts_rep <= 16 );

  fprintf( stderr, "PASS test_valid_normal_blues\n" );
  return 0;
}


/* Benign control: LanguageGroup 1 synthetic em-box hints at standard UPM. */
static int
test_valid_embox_language_group_one( void )
{
  unsigned char  font[4096];
  size_t         flen;
  ByteBuf        priv = { { 0 }, 0 };
  ByteBuf        g1   = { { 0 }, 0 };
  FT_Vector      pts1[16], pts2[16];
  short          npts1 = 0, npts2 = 0, ncontours = 0;


  build_rect_charstring( &g1, 0, 0, 0 );
  cff_dict_int16( &priv, 1 );
  buf_u8( &priv, 12 );
  buf_u8( &priv, 17 ); /* LanguageGroup = 1 */

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv.data, priv.len, g1.data, g1.len );

  if ( load_cff_glyph( font, flen, 1, NULL, 0, 0, 16,
                       pts1, 16, &npts1, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts1 >= 4 && npts1 <= 16 );

  if ( load_cff_glyph( font, flen, 1, NULL, 0, 0, 16,
                       pts2, 16, &npts2, &ncontours ) != 0 )
    return 1;
  if ( npts1 != npts2 ||
       memcmp( pts1, pts2, (size_t)npts1 * sizeof ( FT_Vector ) ) != 0 )
  {
    fprintf( stderr, "test_valid_embox_language_group_one: reload mismatch\n" );
    return 1;
  }

  fprintf( stderr, "PASS test_valid_embox_language_group_one\n" );
  return 0;
}


/* Isolates `csTopEdge += 2 * font->darkenY` (and also tests both edges near
 * INT32_MAX with custom darkening-parameters at 10x16 pt).
 */
static int
test_overflow_bluevalues_top_edge( void )
{
  unsigned char  font[4096];
  size_t         flen;
  ByteBuf        priv  = { { 0 }, 0 };
  ByteBuf        priv2 = { { 0 }, 0 };
  ByteBuf        g1    = { { 0 }, 0 };
  short          npts = 0, ncontours = 0;
  const FT_Int   custom_params[8] = { 566, 300, 1000, 200, 1500, 100, 2000, 0 };


  build_rect_charstring( &g1, 0, 0, 0 );

  /* Subcase A: csBottomEdge = 32500<<16 (safe), csTopEdge = 32767<<16
   * (overflows when adding 2 * darkenY).
   */
  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 32500 );
  cff_dict_int16( &priv, 267 );
  buf_u8( &priv, 6 ); /* BlueValues */

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv.data, priv.len, g1.data, g1.len );

  if ( load_cff_glyph( font, flen, 1, NULL, 0, 64 * 16, 0,
                       NULL, 0, &npts, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts >= 4 );

  /* Subcase B: both csBottomEdge and csTopEdge at 32767<<16. */
  cff_dict_int16( &priv2, 0 );
  cff_dict_int16( &priv2, 0 );
  cff_dict_int16( &priv2, 32767 );
  cff_dict_int16( &priv2, 0 );
  buf_u8( &priv2, 6 );

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv2.data, priv2.len, g1.data, g1.len );

  if ( load_cff_glyph( font, flen, 1, custom_params, 64 * 10, 64 * 16, 0,
                       NULL, 0, &npts, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts >= 4 );

  fprintf( stderr, "PASS test_overflow_bluevalues_top_edge\n" );
  return 0;
}


/* Isolates `csBottomEdge += 2 * font->darkenY`: csBottomEdge = 0x7FFF0000
 * while csTopEdge wraps to INT32_MIN so `zoneHeight = 0x10000 >= 0` and only
 * `csBottomEdge + 2 * font->darkenY` overflows.
 */
static int
test_overflow_bluevalues_bottom_edge( void )
{
  unsigned char  font[4096];
  size_t         flen;
  ByteBuf        priv = { { 0 }, 0 };
  ByteBuf        g1   = { { 0 }, 0 };
  short          npts = 0, ncontours = 0;


  build_rect_charstring( &g1, 0, 0, 0 );

  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 32767 );
  cff_dict_int16( &priv, 1 );
  buf_u8( &priv, 6 ); /* BlueValues */

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv.data, priv.len, g1.data, g1.len );

  if ( load_cff_glyph( font, flen, 1, NULL, 0, 64 * 16, 0,
                       NULL, 0, &npts, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts >= 4 );

  fprintf( stderr, "PASS test_overflow_bluevalues_bottom_edge\n" );
  return 0;
}


/* Isolates `flatFamilyEdge += 2 * font->darkenY` in the FamilyBlues top-zone
 * loop while BlueValues itself stays in normal font-unit range.
 */
static int
test_overflow_family_blues_top_edge( void )
{
  unsigned char  font[4096];
  size_t         flen;
  ByteBuf        priv = { { 0 }, 0 };
  ByteBuf        g1   = { { 0 }, 0 };
  short          npts = 0, ncontours = 0;


  build_rect_charstring( &g1, 0, 0, 0 );

  /* Normal BlueValues: [0, 0, 680, 700] */
  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 680 );
  cff_dict_int16( &priv, 20 );
  buf_u8( &priv, 6 );

  /* Extreme FamilyBlues top zone: [0, 0, 32767, 32767] */
  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 32767 );
  cff_dict_int16( &priv, 0 );
  buf_u8( &priv, 8 );

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv.data, priv.len, g1.data, g1.len );

  if ( load_cff_glyph( font, flen, 1, NULL, 0, 64 * 16, 0,
                       NULL, 0, &npts, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts >= 4 );

  fprintf( stderr, "PASS test_overflow_family_blues_top_edge\n" );
  return 0;
}


/* Isolates `emBoxBottomEdge.dsCoord = cf2_fixedRound(...) - CF2_MIN_COUNTER`
 * in LanguageGroup 1 when `cf2_fixedRound(...)` wraps to INT32_MIN.
 */
static int
test_overflow_embox_bottom_edge( void )
{
  unsigned char  font[4096];
  size_t         flen;
  ByteBuf        top  = { { 0 }, 0 };
  ByteBuf        priv = { { 0 }, 0 };
  ByteBuf        g1   = { { 0 }, 0 };
  short          npts = 0, ncontours = 0;


  build_rect_charstring( &g1, 0, 0, 0 );

  /* FontMatrix [1 0 0 1 0 0] -> units_per_EM = 1 */
  cff_dict_int16( &top, 1 );
  cff_dict_int16( &top, 0 );
  cff_dict_int16( &top, 0 );
  cff_dict_int16( &top, 1 );
  cff_dict_int16( &top, 0 );
  cff_dict_int16( &top, 0 );
  buf_u8( &top, 12 );
  buf_u8( &top, 7 );

  /* LanguageGroup = 1, no BlueValues */
  cff_dict_int16( &priv, 1 );
  buf_u8( &priv, 12 );
  buf_u8( &priv, 17 );

  flen = build_minimal_cff( font, sizeof ( font ), top.data, top.len,
                            priv.data, priv.len, g1.data, g1.len );

  if ( load_cff_glyph( font, flen, 0, NULL, 0, 17476, 0,
                       NULL, 0, &npts, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts >= 4 );

  fprintf( stderr, "PASS test_overflow_embox_bottom_edge\n" );
  return 0;
}


/* Isolates `blues->zone[i].dsFlatEdge + cf2_intToFixed( 1 )` in
 * `cf2_blues_capture` when top-zone `dsFlatEdge == 0x7FFF0000`, and also
 * exercises the symmetric bottom-zone overshoot path at `INT32_MIN` plus an
 * observable bottom-zone overshoot-enforcement check (`suppressOvershoot`
 * FALSE vs TRUE).
 */
static int
test_overflow_capture_top_overshoot( void )
{
  unsigned char  font[4096];
  size_t         flen;
  ByteBuf        priv   = { { 0 }, 0 };
  ByteBuf        priv2  = { { 0 }, 0 };
  ByteBuf        priv_o = { { 0 }, 0 };
  ByteBuf        priv_s = { { 0 }, 0 };
  ByteBuf        g1     = { { 0 }, 0 };
  ByteBuf        g2     = { { 0 }, 0 };
  ByteBuf        g3     = { { 0 }, 0 };
  FT_Vector      pts_ov[16];
  FT_Vector      pts_sup[16];
  short          npts = 0, npts_ov = 0, npts_sup = 0, ncontours = 0;


  /* Top zone capture with dsFlatEdge = 0x7FFF0000 and hstem top at 32767. */
  build_rect_charstring( &g1, 1, 32760, 7 );

  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 32767 );
  cff_dict_int16( &priv, 0 );
  buf_u8( &priv, 6 ); /* BlueValues */
  cff_dict_int16( &priv, 0 );
  buf_u8( &priv, 12 );
  buf_u8( &priv, 9 );  /* BlueScale = 0 (suppressOvershoot = FALSE) */
  cff_dict_int16( &priv, 0 );
  buf_u8( &priv, 12 );
  buf_u8( &priv, 10 ); /* BlueShift = 0 */
  cff_dict_int16( &priv, 0 );
  buf_u8( &priv, 12 );
  buf_u8( &priv, 11 ); /* BlueFuzz = 0 */

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv.data, priv.len, g1.data, g1.len );

  if ( load_cff_glyph( font, flen, 0, NULL, 0, 0, 1000,
                       NULL, 0, &npts, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts >= 4 );

  /* Symmetric bottom zone capture with dsFlatEdge = 0x80000000 (INT32_MIN):
   * csBottomEdge = csTopEdge = -16384<<16 (-0x40000000) matches hstem bottom
   * at -16384 exactly, and 2000 ppem (scale = 2.0) maps dsFlatEdge to
   * INT32_MIN with suppressOvershoot = FALSE.
   */
  build_rect_charstring( &g2, 1, -16384, 7 );

  cff_dict_int16( &priv2, -16384 );
  cff_dict_int16( &priv2, 0 );
  buf_u8( &priv2, 6 ); /* BlueValues */
  cff_dict_int16( &priv2, 0 );
  buf_u8( &priv2, 12 );
  buf_u8( &priv2, 9 );  /* BlueScale = 0 (suppressOvershoot = FALSE) */
  cff_dict_int16( &priv2, 0 );
  buf_u8( &priv2, 12 );
  buf_u8( &priv2, 10 ); /* BlueShift = 0 */
  cff_dict_int16( &priv2, 0 );
  buf_u8( &priv2, 12 );
  buf_u8( &priv2, 11 ); /* BlueFuzz = 0 */

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv2.data, priv2.len, g2.data, g2.len );

  if ( load_cff_glyph( font, flen, 0, NULL, 0, 0, 2000,
                       NULL, 0, &npts, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts >= 4 );

  /* Observable bottom-zone overshoot check: bottom hstem at y = -10 inside
   * BlueValues [-15, 0] with BlueShift = 7 at 48 ppem enforces a 1-pixel
   * downward overshoot when BlueScale = 0 (suppressOvershoot = FALSE) vs
   * snapping to the flat edge 0 when BlueScale = 1 (suppressOvershoot = TRUE).
   */
  build_rect_charstring_at( &g3, 1, -10, 20, -10, 710 );

  cff_dict_int16( &priv_o, -15 );
  cff_dict_int16( &priv_o, 15 );
  buf_u8( &priv_o, 6 ); /* BlueValues [-15, 0] */
  cff_dict_int16( &priv_o, 0 );
  buf_u8( &priv_o, 12 );
  buf_u8( &priv_o, 9 );  /* BlueScale = 0 (suppressOvershoot = FALSE) */
  cff_dict_int16( &priv_o, 7 );
  buf_u8( &priv_o, 12 );
  buf_u8( &priv_o, 10 ); /* BlueShift = 7 */
  cff_dict_int16( &priv_o, 0 );
  buf_u8( &priv_o, 12 );
  buf_u8( &priv_o, 11 ); /* BlueFuzz = 0 */

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv_o.data, priv_o.len, g3.data, g3.len );
  if ( load_cff_glyph( font, flen, 0, NULL, 0, 0, 48,
                       pts_ov, 16, &npts_ov, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts_ov == 4 );

  cff_dict_int16( &priv_s, -15 );
  cff_dict_int16( &priv_s, 15 );
  buf_u8( &priv_s, 6 ); /* BlueValues [-15, 0] */
  cff_dict_int16( &priv_s, 1 );
  buf_u8( &priv_s, 12 );
  buf_u8( &priv_s, 9 );  /* BlueScale = 1.0 (suppressOvershoot = TRUE) */
  cff_dict_int16( &priv_s, 7 );
  buf_u8( &priv_s, 12 );
  buf_u8( &priv_s, 10 ); /* BlueShift = 7 */
  cff_dict_int16( &priv_s, 0 );
  buf_u8( &priv_s, 12 );
  buf_u8( &priv_s, 11 ); /* BlueFuzz = 0 */

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv_s.data, priv_s.len, g3.data, g3.len );
  if ( load_cff_glyph( font, flen, 0, NULL, 0, 0, 48,
                       pts_sup, 16, &npts_sup, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts_sup == 4 );

  if ( pts_ov[0].y >= pts_sup[0].y )
  {
    fprintf( stderr,
             "test_overflow_capture_top_overshoot: expected bottom overshoot "
             "shift (%ld < %ld)\n",
             (long)pts_ov[0].y, (long)pts_sup[0].y );
    return 1;
  }

  fprintf( stderr, "PASS test_overflow_capture_top_overshoot\n" );
  return 0;
}


/* Exercises both `SUB_LONG` and `ADD_LONG` in `dsFlatEdge` boost calculation
 * with `FT_MulFix( csFlatEdge, scale )` at `-0x7FFFFFFF` (`INT32_MIN + 1`)
 * and `+0x7FFFFFFF` (`INT32_MAX`) and nonzero `blues->boost` (guards 32-bit
 * `FT_Long` builds).
 */
static int
test_overflow_boost_flat_edge( void )
{
  unsigned char  font[4096];
  size_t         flen;
  ByteBuf        priv = { { 0 }, 0 };
  ByteBuf        g1   = { { 0 }, 0 };
  FT_Vector      pts1[16];
  FT_Vector      pts2[16];
  short          npts1 = 0, npts2 = 0, ncontours = 0;


  build_rect_charstring( &g1, 0, 0, 0 );

  /* BlueValues: bottom zone [0, 0] and top zone [0x7FFFFFFF, 0x7FFFFFFF]
   * (delta 32768 saturates to +0x7FFFFFFF in CFF fixed parsing, giving a
   * top zone with zoneHeight == 0 and csFlatEdge == INT32_MAX).
   */
  cff_dict_int16( &priv, 0 );
  cff_dict_int16( &priv, 0 );
  cff_dict_int32( &priv, 32768 );
  cff_dict_int16( &priv, 0 );
  buf_u8( &priv, 6 ); /* BlueValues */

  /* OtherBlues: bottom zone [-0x7FFFFFFF, -0x7FFFFFFF] (delta -32768
   * saturates to -0x7FFFFFFF in CFF fixed parsing, giving a bottom zone
   * with zoneHeight == 0 and csFlatEdge == -INT32_MAX == INT32_MIN + 1).
   */
  cff_dict_int16( &priv, -32768 );
  cff_dict_int16( &priv, 0 );
  buf_u8( &priv, 7 ); /* OtherBlues */

  /* BlueScale = 2.0 (stored scaled by 1000 and divided by 1000 in
   * cf2_getBlueMetrics).  At 1000 ppem (scale = 1.0) with maxZoneHeight == 0,
   * scale < blueScale produces blues->boost = 0x4CCD (19661), so
   * FT_MulFix(-0x7FFFFFFF, 0x10000) - boost < INT32_MIN and
   * FT_MulFix(+0x7FFFFFFF, 0x10000) + boost > INT32_MAX on 32-bit FT_Long.
   */
  cff_dict_int16( &priv, 2 );
  buf_u8( &priv, 12 );
  buf_u8( &priv, 9 ); /* BlueScale */

  flen = build_minimal_cff( font, sizeof ( font ), NULL, 0,
                            priv.data, priv.len, g1.data, g1.len );

  if ( load_cff_glyph( font, flen, 0, NULL, 0, 0, 1000,
                       pts1, 16, &npts1, &ncontours ) != 0 )
    return 1;
  assert( ncontours == 1 && npts1 >= 4 && npts1 <= 16 );

  if ( load_cff_glyph( font, flen, 0, NULL, 0, 0, 1000,
                       pts2, 16, &npts2, &ncontours ) != 0 )
    return 1;
  if ( npts1 != npts2 ||
       memcmp( pts1, pts2, (size_t)npts1 * sizeof ( FT_Vector ) ) != 0 )
  {
    fprintf( stderr, "test_overflow_boost_flat_edge: reload mismatch\n" );
    return 1;
  }

  fprintf( stderr, "PASS test_overflow_boost_flat_edge\n" );
  return 0;
}


int
main( void )
{
  if ( test_valid_normal_blues() != 0 )
    return 1;
  if ( test_valid_embox_language_group_one() != 0 )
    return 1;
  if ( test_overflow_bluevalues_top_edge() != 0 )
    return 1;
  if ( test_overflow_bluevalues_bottom_edge() != 0 )
    return 1;
  if ( test_overflow_family_blues_top_edge() != 0 )
    return 1;
  if ( test_overflow_embox_bottom_edge() != 0 )
    return 1;
  if ( test_overflow_capture_top_overshoot() != 0 )
    return 1;
  if ( test_overflow_boost_flat_edge() != 0 )
    return 1;

  fprintf( stderr, "ALL 8 psblues-overflow cases PASSED\n" );
  return 0;
}
