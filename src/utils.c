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

int ims_TileAlloc_init( ims_TileAlloc* alloc ) {
   ims_TilePage* pageptr;
   assert( alloc );
   pageptr = ims_TilePage_new();
   if ( !pageptr ) { return -1; }
   alloc->head = pageptr;
   alloc->curr = pageptr;
   return 0;
}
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

int ims_TileQueue_init( ims_TileQueue* queue ) {

}
int ims_TileQueue_push( ims_TileQueue* queue, ims_Tile* tile ) {
   assert( queue->base );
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

   assert( queue );
   assert( queue->base );
   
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
      //move data - TODO: maybe there's a way to do this 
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

#endif
