#ifndef IMS_TYPES_H
#define IMS_TYPES_H

#define _GNU_SOURCE

#include <stdint.h>
#include <pthread.h>

typedef     uint8_t u8;
typedef    uint16_t u16;
typedef    uint32_t u32;
typedef    uint64_t u64;
typedef __uint128_t u128;
typedef      int8_t i8;
typedef     int16_t i16;
typedef     int32_t i32;
typedef     int64_t i64;
typedef  __int128_t i128;

typedef struct ims_Tile ims_Tile;
typedef struct ims_Game ims_Game;
typedef struct ims_TileAlloc ims_TileAlloc;
typedef struct ims_TilePage ims_TilePage;
typedef struct ims_TilePageHeader ims_TilePageHeader;
typedef struct ims_TileQueue ims_TileQueue;

typedef i8 ims_Input;

#define TODO __builtin_trap()
#define UNREACHABLE __builtin_trap()
#define STRLITLEN( str ) ( sizeof( str ) - 1 )

#define IMS_DIR_RIGHT      0
#define IMS_DIR_UP_RIGHT   1
#define IMS_DIR_UP         2
#define IMS_DIR_UP_LEFT    3
#define IMS_DIR_LEFT       4
#define IMS_DIR_DOWN_LEFT  5
#define IMS_DIR_DOWN       6
#define IMS_DIR_DOWN_RIGHT 7

#define IMS_INPUT_NULL -1
#define IMS_INPUT_MV_RIGHT      0
#define IMS_INPUT_MV_UP_RIGHT   1
#define IMS_INPUT_MV_UP         2
#define IMS_INPUT_MV_UP_LEFT    3
#define IMS_INPUT_MV_LEFT       4
#define IMS_INPUT_MV_DOWN_LEFT  5
#define IMS_INPUT_MV_DOWN       6
#define IMS_INPUT_MV_DOWN_RIGHT 7
#define IMS_INPUT_OPEN 8 //reveal a tile
#define IMS_INPUT_FLAG 9 //flag a tile
#define IMS_INPUT_RESTART 10
#define IMS_INPUT_QUIT 11
#define IMS_INPUT_SAVE 12
#define IMS_INPUT_LOAD 13

#define IMS_TILE_STATE_HIDDEN 0
#define IMS_TILE_STATE_MARKED 1 //flaged
#define IMS_TILE_STATE_REVEAL 2

#define IMS_COLOR_BG 49
#define IMS_COLOR_LINES 37
#define IMS_COLOR_1 94 //blue
#define IMS_COLOR_2 32 //green
#define IMS_COLOR_3 91 //red
#define IMS_COLOR_4 34 //dark blue
#define IMS_COLOR_5 31 //maroon
#define IMS_COLOR_6 36 //cyan
#define IMS_COLOR_7 30 //black
#define IMS_COLOR_8 90 //grey

#define IMS_CHAR_LINE_CROSS "┼" //U+253C = E2 94 BC
#define IMS_CHAR_LINE_VERTI "│" //U+2502 = E2 94 82
#define IMS_CHAR_LINE_HORIZ "─" //U+2500 = E2 94 80
#define IMS_CHAR_LINE_TDOWN "┬" //U+252C = E2 94 AC

#define IMS_CHAR_HIDDEN '-'
#define IMS_CHAR_MARKED 'o'
#define IMS_CHAR_ZERO   ' '
#define IMS_CHAR_MINE   'x'

#define ESCSTR( n ) "\x1b[" #n "m"
#define IMS_STR_N( n ) IMS_CHAR_LINE_VERTI ESCSTR( IMS_COLOR_##n ) #n ESCSTR( IMS_COLOR_LINES )

#define IMS_STR_0 IMS_CHAR_LINE_VERTI " "
#define IMS_STR_1 IMS_STR_N( 1 )
#define IMS_STR_2 IMS_STR_N( 2 )
#define IMS_STR_3 IMS_STR_N( 3 )
#define IMS_STR_4 IMS_STR_N( 4 )
#define IMS_STR_5 IMS_STR_N( 5 )
#define IMS_STR_6 IMS_STR_N( 6 )
#define IMS_STR_7 IMS_STR_N( 7 )
#define IMS_STR_8 IMS_STR_N( 8 )
#define IMS_STR_HIDE IMS_CHAR_LINE_VERTI "-"
#define IMS_STR_MARK IMS_CHAR_LINE_VERTI "o"
#define IMS_STR_MINE IMS_CHAR_LINE_VERTI "x"

#define IMS_STR_ARR { \
   IMS_STR_0, \
   IMS_STR_1, \
   IMS_STR_2, \
   IMS_STR_3, \
   IMS_STR_4, \
   IMS_STR_5, \
   IMS_STR_6, \
   IMS_STR_7, \
   IMS_STR_8, \
   IMS_STR_HIDE, \
   IMS_STR_MARK, \
   IMS_STR_MINE  \
}
#define IMS_LEN_ARR { \
   STRLITLEN( IMS_STR_0 ), \
   STRLITLEN( IMS_STR_1 ), \
   STRLITLEN( IMS_STR_2 ), \
   STRLITLEN( IMS_STR_3 ), \
   STRLITLEN( IMS_STR_4 ), \
   STRLITLEN( IMS_STR_5 ), \
   STRLITLEN( IMS_STR_6 ), \
   STRLITLEN( IMS_STR_7 ), \
   STRLITLEN( IMS_STR_8 ), \
   STRLITLEN( IMS_STR_HIDE ), \
   STRLITLEN( IMS_STR_MARK ), \
   STRLITLEN( IMS_STR_MINE )  \
}
#define IMS_IDX_HIDE  9
#define IMS_IDX_MARK 10
#define IMS_IDX_MINE 11

#define IMS_TILE_SIZE_X 2
#define IMS_TILE_SIZE_Y 2
#define IMS_HUD_SIZE_X 0 //placeholder values

#define IMS_TILE_SIZE_X 2
#define IMS_TILE_SIZE_Y 2
#define IMS_HUD_SIZE_X 0 //placeholder values
#define IMS_HUD_SIZE_Y 0 //placeholder values

#if IMS_TILE_SIZE_X == 2
#define TILEBDR ( IMS_CHAR_LINE_CROSS IMS_CHAR_LINE_HORIZ )
#define TILETOP ( IMS_CHAR_LINE_TDOWN IMS_CHAR_LINE_HORIZ )
#else
#error "IMS_TILE_SIZE_X value not supported"
#endif

#define IMS_RNG_MAX ( ~0ull )

#define IMS_RETRY_MAX 16
#define IMS_BACKOFF_FACTOR 1.5
#define IMS_BACKOFF_INIT_US 1.0

struct ims_Tile {
   ims_Tile* borders[8]; //right, up-right, right, ...
   u8 mines : 4; //number of bordering mines (or ~0 if the tile is a mine)
   u8 flags : 4; //number of bordering flags
   u8 state : 2; //IMS_TILE_STATE_*
   u8 isvis : 1; //is visible (on screen)
};

struct ims_TileAlloc { //linked list of tile page nodes
   ims_TilePage* head;
   ims_TilePage* curr;
   u64 pgsize;
};
struct ims_TileQueue {
   ims_Tile** base;
   u64 cap; //maximum possible number of elements
   u64 len; //number of elements
   u64 begin; //pop index
   u64 end; //push index
   u64 pgsize;
};
struct ims_Game {
   //game data
   struct pos  {
      ims_Tile* curr; //currently selected tile (cursor)
      i64 x; //x coordinate of curr
      i64 y; //y coordinate of curr
   } pos;
   struct view {
      ims_Tile* curr; //current center of screen
      i64 x; //x coordinate of the center of the screen
      i64 y; //y coordinate of the center of the screen
      i32 h; //screen height
      i32 w; //screen width
      u32 m; //margin

      char* topstr; //top border string
      char* bdrstr; //border string
      i32   bdrlen; //border string length (border string length == top border string length)

      struct hud {
         i8    h;
         i32   cap;
         i32   len;
         i32   xlen;
         i32   ylen;
         i32   tlen;
         char* str;
         char* xstr;
         char* ystr;
         char* tstr;
      } hud;
   } view;
   u8 live : 1; //is the player alive
   u64 revTileCount; //number of revealed tiles
   pthread_mutex_t tcm; //tile count mutex

   u64 seed;
   u64 mineThreshold; //proportional to the odds of a tile being a mine

   //queue of zero tiles to be opened
   ims_TileQueue zeroQueue; //queue for tiles with 0 bordering mines to be cleared, implemented as a circular buffer
   pthread_mutex_t zqMutex;
   pthread_cond_t  zqCond;
   
   //owned resources
   ims_TileAlloc alloc; //tile allocator
   pthread_t* threads;
   u32 threadCount;
   int threadPrio;

   int  infd; //input file descriptor
   int outfd; //output file descriptor
};

struct ims_TilePageHeader {
   ims_TilePage* nextPage;
   ims_TilePage* prevPage;
   int pageSize; //size of the page in bytes
   u32 rem; //the number of tiles remaining to be allocated
   ims_Tile* curr; //the next tile that will be returned
};
struct ims_TilePage { //header-prefixed vector of tiles used as a bump allocator
   ims_TilePageHeader header;
   ims_Tile tiles[];
};

int ims_Game_init( ims_Game*, u32 threadCount, u64 seed, float propMine, int prio /*for pthread_setschedprio*/ );
int ims_Game_free( ims_Game* );
int ims_Game_revealTile( ims_Game*, ims_Tile* );
int ims_Game_flagTile( ims_Game*, ims_Tile* );
int ims_Game_unflagTile( ims_Game*, ims_Tile* );
ims_Tile* ims_Game_getTileAbs( ims_Game*, i64 x, i64 y ); //get tile by absolute position
ims_Tile* ims_Game_getTileRel( ims_Game*, i64 x, i64 y ); //get tile by relative position (offeset from cursor)
ims_Tile* ims_Game_getTileOne( ims_Game* ); //get the first tile to be drawn (top-left)
int ims_Game_handleInput( ims_Game*, ims_Input );

int ims_View_init( ims_Game*, i32 margin );
int ims_View_render( ims_Game* );
int ims_View_reinitHUD( ims_Game* );

int ims_TileQueue_init( ims_TileQueue* );
int ims_TileQueue_push( ims_TileQueue*, ims_Tile* );
ims_Tile* ims_TileQueue_pop( ims_TileQueue* );
int ims_TileQueue_realloc( ims_TileQueue* );
int ims_TileQueue_makeContig( ims_TileQueue* );

int ims_TileAlloc_init( ims_TileAlloc* );
ims_Tile* ims_TileAlloc_alloc( ims_TileAlloc* );
ims_TilePage* ims_TilePage_new( u64 pgsize );

u64 rand64_3( u64, u64, u64 ); //based on rapidhash (rapid_mix and rapid_mum)

#endif
