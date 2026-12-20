#ifndef IMS_GAME_C
#define IMS_GAME_C

#include "header/ims.h"

#include <unistd.h>
#include <sys/mman.h>
#include <pthread.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#include <assert.h>

const static i8 OFFSET_MAP_X[] = {
   [ IMS_INPUT_MV_RIGHT      ] =  1,
   [ IMS_INPUT_MV_UP_RIGHT   ] =  1,
   [ IMS_INPUT_MV_UP         ] =  0,
   [ IMS_INPUT_MV_UP_LEFT    ] = -1,
   [ IMS_INPUT_MV_LEFT       ] = -1,
   [ IMS_INPUT_MV_DOWN_LEFT  ] = -1,
   [ IMS_INPUT_MV_DOWN       ] =  0,
   [ IMS_INPUT_MV_DOWN_RIGHT ] =  1
};
const static i8 OFFSET_MAP_Y[] = {
   [ IMS_INPUT_MV_RIGHT      ] =  0,
   [ IMS_INPUT_MV_UP_RIGHT   ] =  1,
   [ IMS_INPUT_MV_UP         ] =  1,
   [ IMS_INPUT_MV_UP_LEFT    ] =  1,
   [ IMS_INPUT_MV_LEFT       ] =  0,
   [ IMS_INPUT_MV_DOWN_LEFT  ] = -1,
   [ IMS_INPUT_MV_DOWN       ] = -1,
   [ IMS_INPUT_MV_DOWN_RIGHT ] = -1
};

void* zqThreadFn( void* );

ims_Tile* ims_TileAlloc_alloc( ims_TileAlloc* alloc ) {
   //var decls
   ims_Tile* tile;
   ims_TilePage* page;
   //null checks
   assert( alloc );
   assert( alloc->head );
   assert( alloc->curr );
   //check that there is space left on the current page
   if ( alloc->curr->header.rem ) {
      page = alloc->curr;
   }
   else {
      //no space left - allocate a new page
      page = ims_TilePage_new();
      if ( !page ) { return NULL; }
      //push page to page list
      page->header.prevPage = alloc->curr;
      alloc->curr->header.nextPage = page;
      alloc->curr = page;
   }
   //bump
   --page->header.rem;
   tile = page->header.curr++;
   //return
   return tile;
}
ims_TilePage* ims_TilePage_new() {
   ims_TilePage* page;
   int pageSize;
   u32 avail;
   u32 elems;

   //allocate page
   pageSize = getpagesize();
   page = mmap(
      NULL,
      pageSize,
      PROT_READ | PROT_WRITE,
      MAP_SHARED | MAP_ANONYMOUS,
      -1, 0
   );
   if ( !page ) { return NULL; }
   //initialize header
   avail = pageSize - (int)sizeof( ims_TilePageHeader );
   elems = avail / (int)sizeof( ims_Tile );
   page->header.pageSize = pageSize;
   page->header.rem = elems;
   page->header.curr = page->tiles;
   //return
   return page;
}

int ims_Game_init( ims_Game* game, u32 threadCount, u64 seed, float propMine, int prio /*for pthread_setschedprio*/ ) {
   //var decls
   pthread_t* tidIt;
   int res;
   int i;

   //status
   game->live = 1;
   game->revTileCount = 0;
   pthread_mutex_init( &game->tcm, 0 );

   game->seed = seed;
   game->mineThreshold = (u64)( propMine * IMS_RNG_MAX );
   //zero queue
   game->zeroQueue;
   pthread_mutex_init( &game->zqMutex, 0 );
   pthread_cond_init( &game->zqCond, 0 );
   //tile allocator
   game->alloc;
   //threads
   game->threadCount = threadCount;
   game->threadPrio = prio;
   tidIt = malloc( threadCount * sizeof( pthread_t ) );
   if ( !tidIt ) { TODO; }
   game->threads = tidIt;
   i = threadCount;
   while ( i-- ) {
      res = pthread_create( tidIt, 0, &zqThreadFn, 0 );
      if ( res ) { TODO; }
      res = pthread_setschedprio( *tidIt, prio );
      if ( res ) { TODO; }
      ++tidIt;
   }
   //fds
   game-> infd = STDIN_FILENO;
   game->outfd = STDOUT_FILENO;
}

int ims_Game_handleInput( ims_Game* game, ims_Input input ) {
   //var decls
   ims_Tile* tile;
   ims_Tile** it;
   int i;
   i8 dx;
   i8 dy;
   i64 vdx;
   i64 vdy;
   //asserts
   assert( game );
   //input handler
   switch ( input ) {
      case IMS_INPUT_NULL:
         TODO;
      case IMS_INPUT_MV_RIGHT     :
      case IMS_INPUT_MV_UP_RIGHT  :
      case IMS_INPUT_MV_UP        :
      case IMS_INPUT_MV_UP_LEFT   :
      case IMS_INPUT_MV_LEFT      :
      case IMS_INPUT_MV_DOWN_LEFT :
      case IMS_INPUT_MV_DOWN      :
      case IMS_INPUT_MV_DOWN_RIGHT:
         //calculate changes
         tile = game->curr->borders[ input ];
         dx = OFFSET_MAP_X[ input ];
         dy = OFFSET_MAP_Y[ input ];
         //make changes
         game->curr = tile;
         game->pos.x += dx;
         game->pos.y += dy;
         //upate view
         vdx = game->pos.x - game->view.x;
         vdy = game->pos.y - game->view.y;
         if ( vdx * dx > game->view.m ) {
            game->view.x += dx;
         }
         if ( vdy * dy > game->view.m ) {
            game->view.y += dy;
         }
         //break
         break;
      case IMS_INPUT_OPEN: //try to open a tile
         if ( !game->live ) { break; } //cant open tiles in a dead game
         tile = game->curr;
         switch ( tile->state ) {
            case IMS_TILE_STATE_HIDDEN:
               //reveal tile
               ims_Game_revealTile( game, tile );
               //break
               break;
            case IMS_TILE_STATE_MARKED:
               //check if the right number of bordering tiles are flagged
               if ( tile->mines != tile->flags ) {
                  break;
               }
               //reveal each bordering tile
               it = tile->borders;
               i = 7;
               do {
                  ims_Game_revealTile( game, *it );
                  ++it;
               } while ( --i );
               //break
               break;
            case IMS_TILE_STATE_REVEAL:
            case IMS_TILE_STATE_REVBDR:
               //break
               break;
         }
         break;
      case IMS_INPUT_FLAG:
         if ( !game->live ) { break; } //cant open tiles in a dead game
         tile = game->curr;
         switch ( tile->state ) {
            case IMS_TILE_STATE_HIDDEN: //flagging a hidden tile flags it
               ims_Game_flagTile( game, tile );
               break;
            case IMS_TILE_STATE_MARKED: //flagging a marked tile unflags it
               ims_Game_unflagTile( game, tile );
               break;
            case IMS_TILE_STATE_REVEAL: //cant flag revealed tiles
               break;
            case IMS_TILE_STATE_REVBDR: //cant flag revealed tiles
               break;
         }
      case IMS_INPUT_RESTART:
      case IMS_INPUT_QUIT:
      case IMS_INPUT_SAVE:
      case IMS_INPUT_LOAD:
         TODO;
   }
}

int ims_Game_revealTile( ims_Game* game, ims_Tile* tile ) {
   //asserts
   assert( game );
   assert( tile );
   //mark tile as revealed
   tile->state = IMS_TILE_STATE_REVEAL;
   if ( tile->mines == ~0 ) { //user opened a mine
      game->live = 0; //kill the game
   }
   else if ( tile->mines ) { //user opened a safe tile bordering mines
      //increment number of revealed tiles
      pthread_mutex_lock( &game->tcm );
      game->revTileCount++;
      pthread_mutex_unlock( &game->tcm );
   }
   else { //user opened a tile with no bordering mines
      //claim mutex
      pthread_mutex_lock( &game->zqMutex );
      //push
      ims_TileQueue_push( &game->zeroQueue, tile );
      //release mutex
      pthread_mutex_unlock( &game->zqMutex );
   }
   //return
   return 0;
}
int ims_Game_flagTile( ims_Game* game, ims_Tile* tile ) {
   ims_Tile** it;
   int i;
   //asserts
   assert( game );
   assert( tile );
   assert( tile->state == IMS_TILE_STATE_HIDDEN );
   //mark tile
   tile->state = IMS_TILE_STATE_MARKED;
   //increment neighboring flag counts
   it = tile->borders;
   i = 8;
   while ( i-- ) {
      ( *it )->flags++;
      ++it;
   }
}
int ims_Game_unflagTile( ims_Game* game, ims_Tile* tile ) {
   ims_Tile** it;
   int i;
   //asserts
   assert( game );
   assert( tile );
   assert( tile->state == IMS_TILE_STATE_MARKED );
   //mark tile
   tile->state = IMS_TILE_STATE_HIDDEN;
   //increment neighboring flag counts
   it = tile->borders;
   i = 8;
   while ( i-- ) {
      ( *it )->flags--;
      ++it;
   }
}

int ims_TileQueue_push( ims_TileQueue* queue, ims_Tile* tile ) {
   //check that there is space left
   if ( queue->len >= queue->cap ) {
      ims_TileQueue_realloc( queue );
   }
   //push
   queue->base[ queue->end++ ] = tile;
   if ( queue->end >= queue->cap ) { queue->end = 0; }
   //return
   return 0;
}
int ims_TileQueue_realloc( ims_TileQueue* queue ) {
   //var decls
   void* res;
   void* ptr;
   int pgsize;
   int error;
   u64 elems;
   u64 oldsize;
   
   //make sure the live part of the buffer is contiguous (does not preserve the order of elements, but it should happen rarely enough to not matter)
   ims_TileQueue_makeContig( queue );

   //get sizes
   oldsize = queue->cap * sizeof( ims_Tile* );
   pgsize = getpagesize();
   elems = pgsize / sizeof( ims_Tile* );

   //try to extend the back of the queue
   ptr = queue->base + queue->cap;
   res = mmap(
      ptr,
      pgsize,
      PROT_READ | PROT_WRITE,
      MAP_FIXED_NOREPLACE | MAP_SHARED | MAP_ANONYMOUS,
      -1, 0
   );
   error = errno;
   //check for success
   if ( res ) {
      //increase capacity
      queue->cap += elems;
      //return
      return 0;
   }
   //check errno
   if ( error != EEXIST ) { TODO; }

   //try to extend the front of the queue
   ptr = ( (u8*)queue->base ) - pgsize;
   res = mmap(
      ptr,
      pgsize,
      PROT_READ | PROT_WRITE,
      MAP_FIXED_NOREPLACE | MAP_SHARED | MAP_ANONYMOUS,
      -1, 0
   );
   error = errno;
   //check for success
   if ( res ) {
      //move data
      memmove( res, queue->base, oldsize );
      //update base
      queue->base = res;
      //increase capacity
      queue->cap += elems;
      //return
      return 0;
   }
   //check errno
   if ( error != EEXIST ) { TODO; }

   //try to move the queue
   res = mmap(
      0,
      pgsize + oldsize,
      PROT_READ | PROT_WRITE,
      MAP_SHARED | MAP_ANONYMOUS,
      -1, 0
   );
   //check for success
   if ( res ) {
      //move data
      memcpy( res, queue->base, oldsize );
      //update base
      queue->base = res;
      //increase capacity
      queue->cap += elems;
      //return
      return 0;
   }
   
   //everything failed
   return -1;
}
int ims_TileQueue_makeContig( ims_TileQueue* queue ) {
   //var decls
   void* dest;
   void*  src;
   size_t len;

   //special case for when the buffer is full
   if ( queue->cap == queue->len ) {
      queue->begin = 0;
      queue->end = queue->cap;
   }
   //general case
   else if ( queue->end < queue->begin ) {
      //calculate args
      dest = queue->base + queue->end;
      src = queue->base + queue->begin;
      len = ( queue->cap - queue->begin ) * sizeof( ims_Tile* );
      //perform move
      memmove( dest, src, len );
      //update bounds
      queue->end += queue->begin;
      queue->begin = 0;
   }
}

//reimplementation of `rapid_mix` from rapidhash by Nicolas De Carli <github.com/Nicoshev/rapidhash/>
u64 rapid_mix( u64 a, u64 b ) {
   //var decls
   u128 prod;
   u64 res;
   u64 lo;
   u64 hi;
   //128-bit multiplication
   prod  = a;
   prod *= b;
   lo = (u64)  prod;
   hi = (u64)( prod >> 64 );
   //xor upper and lower bits
   res  = lo ^ hi;
   //xor with inputs
   res ^= a;
   res ^= b;
   //return
   return res;
}
u64 rand64_3( u64 seed, u64 secret1, u64 secret2 ) {
   return seed ^ rapid_mix( seed ^ secret2, secret1 );
}

void* zqThreadFn( void* p ) {
   //var decls
   ims_Game* game = p;
   ims_Tile* tile;
   int res;
   //core loop
   while ( game->live || game->zeroQueue.len ) {
      //lock mutex
      res = pthread_mutex_lock( &game->zqMutex );
      if ( res ) { TODO; }
      //wait for condition to be signalled (can't fail, so no error checking needed)
      pthread_cond_wait( &game->zqCond, &game->zqMutex );
      
      //pop tile from the queue
      tile = ims_TileQueue_pop( &game->zeroQueue );
      if ( !tile ) { TODO; }
      //re-emit signal if it is not empty (can't fail, so no error checking needed)
      if ( game->zeroQueue.len ) {
         pthread_cond_signal( &game->zqCond );
      }
      //release mutex if it is empty (pthread_cond_wait claims it when it returns)
      else {
         res = pthread_mutex_unlock( &game->zqMutex );
         if ( !res ) { TODO; }
      }
      //process tile
      TODO;
   }
   //return
   return 0;
}

#endif
