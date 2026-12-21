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
   res = ims_TileQueue_init( &game->zeroQueue );
   if ( res ) { TODO; }
   pthread_mutex_init( &game->zqMutex, 0 );
   pthread_cond_init( &game->zqCond, 0 );
   //tile allocator
   res = ims_TileAlloc_init( &game->alloc );
   if ( res ) { TODO; }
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
