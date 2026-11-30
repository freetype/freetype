/* Regression for issue #1494: dynamic `CF2_HintMapRec::edge' allocation,
 * multi-contour deep copy, `cntrmask' cleanup, and OOM error recovery.
 * Distributed under the FreeType project license, LICENSE.TXT.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H


typedef struct  MemTracker_
{
  struct FT_MemoryRec_  memory;
  unsigned long         call_index;
  unsigned long         fail_at;
  long                  live_blocks;
  int                   triggered_oom;

} MemTracker;


static void*
tracked_alloc( FT_Memory  memory,
               long       size )
{
  MemTracker*  tracker = (MemTracker*)memory->user;
  void*        block;


  if ( size <= 0 )
    return NULL;

  tracker->call_index++;
  if ( tracker->fail_at && tracker->call_index == tracker->fail_at )
  {
    tracker->triggered_oom = 1;
    return NULL;
  }

  block = malloc( (size_t)size );
  if ( block )
    tracker->live_blocks++;

  return block;
}


static void
tracked_free( FT_Memory  memory,
              void*      block )
{
  MemTracker*  tracker = (MemTracker*)memory->user;


  if ( !block )
    return;

  tracker->live_blocks--;
  free( block );
}


static void*
tracked_realloc( FT_Memory  memory,
                 long       cur_size,
                 long       new_size,
                 void*      block )
{
  MemTracker*  tracker = (MemTracker*)memory->user;
  void*        new_block;


  (void)cur_size;

  if ( !block )
    return tracked_alloc( memory, new_size );

  if ( new_size <= 0 )
  {
    tracked_free( memory, block );
    return NULL;
  }

  tracker->call_index++;
  if ( tracker->fail_at && tracker->call_index == tracker->fail_at )
  {
    tracker->triggered_oom = 1;
    return NULL;
  }

  new_block = realloc( block, (size_t)new_size );
  return new_block;
}


static void
mem_tracker_init( MemTracker*  tracker )
{
  memset( tracker, 0, sizeof ( *tracker ) );
  tracker->memory.user    = tracker;
  tracker->memory.alloc   = tracked_alloc;
  tracker->memory.free    = tracked_free;
  tracker->memory.realloc = tracked_realloc;
}


typedef struct  GlyphCase_
{
  FT_ULong  ch;
  short     expected_contours;
  short     expected_points;
  int       expect_hint_delta;
  int       expect_hinted_error;

} GlyphCase;


static int
check_glyph_case( FT_Face           face,
                  const GlyphCase*  tc,
                  FT_UInt           ppem )
{
  FT_Error   error;
  FT_Vector  hinted_pts[16];
  FT_Vector  unhinted_pts[16];
  short      n_points;
  int        i;
  int        differ = 0;


  error = FT_Set_Pixel_Sizes( face, ppem, ppem );
  if ( error )
  {
    fprintf( stderr, "FT_Set_Pixel_Sizes(%u) failed: %d\n", ppem, error );
    return 1;
  }

  error = FT_Load_Char( face, tc->ch, FT_LOAD_DEFAULT | FT_LOAD_NO_BITMAP );
  if ( tc->expect_hinted_error )
  {
    if ( !error )
    {
      fprintf( stderr, "'%c' ppem=%u: expected error for >96 hints\n",
               (int)tc->ch, ppem );
      return 1;
    }
    return 0;
  }

  if ( error )
  {
    fprintf( stderr, "FT_Load_Char('%c', ppem=%u) failed: %d\n",
             (int)tc->ch, ppem, error );
    return 1;
  }

  if ( face->glyph->outline.n_contours != tc->expected_contours ||
       face->glyph->outline.n_points   != tc->expected_points   )
  {
    fprintf( stderr,
             "'%c' ppem=%u: got %d contours / %d points, expected %d / %d\n",
             (int)tc->ch, ppem,
             (int)face->glyph->outline.n_contours,
             (int)face->glyph->outline.n_points,
             (int)tc->expected_contours,
             (int)tc->expected_points );
    return 1;
  }

  n_points = face->glyph->outline.n_points;
  memcpy( hinted_pts,
          face->glyph->outline.points,
          (size_t)n_points * sizeof ( FT_Vector ) );

  /* Reloading the same glyph must produce bit-identical coordinates. */
  error = FT_Load_Char( face, tc->ch, FT_LOAD_DEFAULT | FT_LOAD_NO_BITMAP );
  if ( error )
    return 1;

  if ( memcmp( hinted_pts,
               face->glyph->outline.points,
               (size_t)n_points * sizeof ( FT_Vector ) ) != 0 )
  {
    fprintf( stderr, "'%c' ppem=%u: non-deterministic hinted outline\n",
             (int)tc->ch, ppem );
    return 1;
  }

  error = FT_Load_Char( face, tc->ch,
                        FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP );
  if ( error )
  {
    fprintf( stderr, "FT_Load_Char('%c', NO_HINTING) failed: %d\n",
             (int)tc->ch, error );
    return 1;
  }

  memcpy( unhinted_pts,
          face->glyph->outline.points,
          (size_t)n_points * sizeof ( FT_Vector ) );

  for ( i = 0; i < n_points; i++ )
    if ( hinted_pts[i].x != unhinted_pts[i].x ||
         hinted_pts[i].y != unhinted_pts[i].y )
      differ = 1;

  if ( tc->expect_hint_delta && ppem == 24 && !differ )
  {
    fprintf( stderr, "'%c' ppem=%u: hinted outline unexpectedly identical "
                     "to unhinted outline\n",
             (int)tc->ch, ppem );
    return 1;
  }

  return 0;
}


static int
test_oom_for_glyph( FT_Face     face,
                    MemTracker* tracker,
                    FT_ULong    ch,
                    FT_UInt     ppem )
{
  FT_Error       error;
  FT_Vector      baseline_pts[16];
  short          n_points;
  unsigned long  load_allocs;
  unsigned long  step;


  error = FT_Set_Pixel_Sizes( face, ppem, ppem );
  if ( error )
    return 1;

  tracker->call_index = 0;
  tracker->fail_at    = 0;

  error = FT_Load_Char( face, ch, FT_LOAD_DEFAULT | FT_LOAD_NO_BITMAP );
  if ( error )
    return 1;

  load_allocs = tracker->call_index;
  n_points    = face->glyph->outline.n_points;
  memcpy( baseline_pts,
          face->glyph->outline.points,
          (size_t)n_points * sizeof ( FT_Vector ) );

  for ( step = 1; step <= load_allocs; step++ )
  {
    tracker->call_index    = 0;
    tracker->fail_at       = step;
    tracker->triggered_oom = 0;

    /* Must not crash, assert, or corrupt `face' when allocation `step' fails. */
    (void)FT_Load_Char( face, ch, FT_LOAD_DEFAULT | FT_LOAD_NO_BITMAP );

    if ( !tracker->triggered_oom )
    {
      fprintf( stderr, "'%c': OOM step %lu/%lu was not reached\n",
               (int)ch, step, load_allocs );
      return 1;
    }

    /* Subsequent load without OOM must succeed with identical coordinates. */
    tracker->fail_at = 0;
    error = FT_Load_Char( face, ch, FT_LOAD_DEFAULT | FT_LOAD_NO_BITMAP );
    if ( error )
    {
      fprintf( stderr, "'%c': recovery after OOM step %lu failed: %d\n",
               (int)ch, step, error );
      return 1;
    }

    if ( face->glyph->outline.n_points != n_points       ||
         memcmp( baseline_pts,
                 face->glyph->outline.points,
                 (size_t)n_points * sizeof ( FT_Vector ) ) != 0 )
    {
      fprintf( stderr, "'%c': outline mismatch after OOM step %lu\n",
               (int)ch, step );
      return 1;
    }
  }

  printf( "PASS '%c' ppem=%u (%lu allocation steps fault-injected)\n",
          (int)ch, ppem, load_allocs );
  return 0;
}


int
main( int     argc,
      char**  argv )
{
  static const GlyphCase  cases[] =
  {
    { 'A', 3, 12, 1, 0 },  /* 20 hstemhm + 4 vstemhm, cntrmask, 3 contours */
    { 'B', 2,  8, 1, 0 },  /* 96 hstemhm (192 edges), cntrmask, 2 contours */
    { 'C', 2,  8, 0, 0 },  /* 0 stems, 2 contours                          */
    { 'D', 1,  4, 0, 1 }   /* 97 hstemhm (> CF2_MAX_HINTS, rejected)       */
  };

  MemTracker  tracker;
  FT_Library  library = NULL;
  FT_Face     face    = NULL;
  FT_Error    error;
  size_t      i;
  int         failures = 0;


  if ( argc != 2 )
  {
    fprintf( stderr, "usage: issue-1494 FONT\n" );
    return 2;
  }

  mem_tracker_init( &tracker );

  error = FT_New_Library( &tracker.memory, &library );
  if ( error )
  {
    fprintf( stderr, "FT_New_Library failed: %d\n", error );
    return 1;
  }

  FT_Add_Default_Modules( library );
  FT_Set_Default_Properties( library );

  error = FT_New_Face( library, argv[1], 0, &face );
  if ( error )
  {
    fprintf( stderr, "FT_New_Face(%s) failed: %d\n", argv[1], error );
    FT_Done_Library( library );
    return 1;
  }

  for ( i = 0; i < sizeof ( cases ) / sizeof ( cases[0] ); i++ )
  {
    failures |= check_glyph_case( face, &cases[i], 24 );
    failures |= check_glyph_case( face, &cases[i], 200 );
  }

  /* Fault-inject every allocation step on the 40-edge and 192-edge glyphs. */
  failures |= test_oom_for_glyph( face, &tracker, 'A', 200 );
  failures |= test_oom_for_glyph( face, &tracker, 'B', 200 );
  failures |= test_oom_for_glyph( face, &tracker, 'C', 200 );

  FT_Done_Face( face );
  FT_Done_Library( library );

  if ( tracker.live_blocks != 0 )
  {
    fprintf( stderr, "Memory leak detected: %ld live blocks remaining\n",
             tracker.live_blocks );
    failures = 1;
  }

  return failures ? 1 : 0;
}

/* EOF */
