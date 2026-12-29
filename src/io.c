#ifndef IMS_IO_C
#define IMS_IO_C

#include "header/ims.h"

#include <stdlib.h>
#include <assert.h>
#include <termios.h>
#include <unistd.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <tgmath.h>
#include <string.h>
#include <errno.h>

#define IMS_TERM_STATUS_UNINIT 0
#define IMS_TERM_STATUS_INIT 1
#define IMS_TERM_STATUS_PLAY 2
#define IMS_TERM_STATUS_SUSP 3
#define IMS_TERM_STATUS_EXIT 4
static struct termState {
   //current status
   int status;
   //termios state for use in the game
   struct termios gameStdin;
   //termios state before initialization (to be restore atexit)
   struct termios savedStdin;
} termState = { .status = IMS_TERM_STATUS_UNINIT };

static char const* ims_strArr[] = IMS_STR_ARR;
static int  const  ims_lenArr[] = IMS_LEN_ARR;

typedef i64(*rdwrfn_t)( int, void*, u64 );

void cleanupAtExit();
void termStateSigHandler( int );
int terminalInitState();
int terminalRestoreState();
int terminalSetState();
extern void zqThreadFn( void* );
i64 fdread ( int fd, void      * buf, i64 len ); //read with error handling
i64 fdwrite( int fd, void const* buf, i64 len ); //write with error handling
inline i64 fdrdwr( int fd, void* buf, i64 len, rdwrfn_t fn ); //helper function for fdread and fdwrite
#define FDWRITELIT( fd, str ) fdwrite( fd, str, sizeof( str ) - 1 )
char* printCoord( char* dest, i64 coord, char axis, u8 lines, u8 lineThresh, u8 lenSelf, u8 lenOther, u8 pad );
u8 calcIntStrLen_u( u64 );
u8 calcIntStrLen_i( i64 );
char* intToStr_u( char*, u64 );
char* intToStr_i( char*, i64 );

i64 fdread ( int fd, void      * buf, i64 len ) { return fdrdwr( fd,        buf, len, read  ); }
i64 fdwrite( int fd, void const* buf, i64 len ) { return fdrdwr( fd, (void*)buf, len, (rdwrfn_t)write ); }
i64 fdrdwr( int fd, void* buf, i64 len, rdwrfn_t fn ) {
   //var decls
   i8 retriesLeft;
   float sleepTime_us;
   useconds_t t;
   void* ptr;
   i64 rem;
   i64 res;
   int err;
   //asserts
   assert( buf );
   assert( len > 0 );
   //initialization
   rem = len;
   ptr = buf;
   retriesLeft = IMS_RETRY_MAX;
   sleepTime_us = IMS_BACKOFF_INIT_US;
   //core loop
   while ( 1 ) {
      //issue write syscall
      res = fn( fd, ptr, rem );
      //save errno
      err = errno;
      //handle results
      if ( res < 0 ) { //handle errors
         switch ( err ) {
            //recoverable errors
            case EAGAIN: //write to nonblocking fd that would block
               t = (useconds_t)sleepTime_us;
               goto EXP_BACKOFF;
            case EDQUOT: //user exceeded their quota of disk blocks on fd's file system
               t = (useconds_t)( 8 * sleepTime_us );
EXP_BACKOFF:
               usleep( t );
               sleepTime_us *= IMS_BACKOFF_FACTOR;
               break;
            case EINTR: //call interrupted by a signal
            case EIO: //low-level error
               break;
            //fatal errors
            case EBADF: //invalid file descriptor
            case EDESTADDRREQ: //socket without peer address
            case EFAULT: //buf is outside of the accessible address space
            case EFBIG: //fd is too large to be written to
            case EINVAL: //fd can't be written to
            case ENOSPC: //fd's device is full
            case EPERM: //fd is sealed
            case EPIPE: //fd is a pipe with a closed read end
               goto done;
            //unhandled errors (device-specific)
            default:
               goto done;
         }
         //loop condition
         if ( !--retriesLeft ) {
            break;
         }
      }
      else { //successful read
         //reduce remaining number of bytes to read
         rem -= res;
         assert( rem >= 0 );
         //loop condition
         if ( !rem ) {
            break;
         }
         //adjust data pointer
         ptr += res;
         //reset exponential backoff
         sleepTime_us = IMS_BACKOFF_INIT_US;
      }
   }
done:
   if ( rem == len ) { //nothing was read
      return -1;
   }
   return rem;
}

int terminalRestoreState() {
   int res;
   assert( termState.status );
   //restore stdin
   res = tcsetattr( STDIN_FILENO, 0, &termState.savedStdin );
   if ( res ) { return res; }

   return 0;
}
int terminalSetState() { //assumes termState variables have already been initialized properly
   int res;
   assert( termState.status );
   //set stdin
   res = tcsetattr( STDIN_FILENO, 0, &termState.gameStdin );
   if ( res ) { return res; }

   return 0;
}
void cleanupAtExit() {
   if ( termState.status && termState.status != IMS_TERM_STATUS_EXIT ) {
      terminalRestoreState();
      termState.status = IMS_TERM_STATUS_EXIT;
   }
}
void termStateSigHandler( int sig ) {
   //var decls
   int res;
   struct sigaction act;
   //short-circuit if the terminal state has not been initialized
   if ( termState.status == IMS_TERM_STATUS_UNINIT ) {
      return;
   }
   //handle signal
   switch ( sig ) {
      //signals that close the program
      case SIGABRT:
      case SIGQUIT:
      case SIGTERM:
      case SIGINT:
         //restore terminal state
         cleanupAtExit();
         //restore default signal handler
         act.sa_handler = SIG_DFL;
         sigemptyset( &act.sa_mask );
         act.sa_flags = 0;
         res = sigaction( sig, &act, 0 );
         if ( res ) { abort(); }
         //raise signal again
         res = raise( sig );
         if ( res ) { abort(); }
         //break (should be unreachable but just in case)
         break;
      case SIGTSTP: // C-z handler
         //restore terminal state
         res = terminalRestoreState();
         if ( res ) { TODO; }
         //set terminal status
         termState.status = IMS_TERM_STATUS_SUSP;
         //raise SIGSTOP
         res = raise( SIGSTOP );
         if ( res ) { TODO; }
         //break
         break;
      case SIGCONT: //resume after C-z
         //reset terminal state
         res = terminalSetState();
         if ( res ) { TODO; }
         //set terminal status
         termState.status = IMS_TERM_STATUS_PLAY;
         //break
         break;
   }
}
int terminalInitState() {
   //var decls
   int res;
   struct sigaction act;
   //asserts
   assert( !termState.status );

   //save current termios settings (done before the atexit handler to ensure that a correct state is used)
   res = tcgetattr( STDIN_FILENO, &termState.savedStdin );
   if ( res ) { TODO; }
   //register function to restore terminal state with atexit (done before changing state to ensure the program restores termios state)
   res = atexit( &cleanupAtExit );
   if ( res ) { TODO; }
   //register signal handlers to restore terminal state atexit - TODO: only set for non-ignored signals
   act.sa_handler = &termStateSigHandler;
   sigemptyset( &act.sa_mask );
   act.sa_flags = 0;
   res = sigaction( SIGABRT, &act, 0 ); if ( res ) { TODO; }
   res = sigaction( SIGQUIT, &act, 0 ); if ( res ) { TODO; }
   res = sigaction( SIGTERM, &act, 0 ); if ( res ) { TODO; }
   res = sigaction( SIGINT , &act, 0 ); if ( res ) { TODO; }
   res = sigaction( SIGTSTP, &act, 0 ); if ( res ) { TODO; }
   res = sigaction( SIGCONT, &act, 0 ); if ( res ) { TODO; }
   //set termState variables
   res = tcgetattr( STDIN_FILENO, &termState.gameStdin );
   if ( res ) { TODO; }
   termState.gameStdin.c_lflag &= ~( ECHO | ICANON );
   termState.status = IMS_TERM_STATUS_INIT;
   //set terminal state
   res = terminalSetState();
   if ( res ) { TODO; }

   //return
   return 0;
}

int ims_View_init( ims_Game* game, i32 margin ) {
   //var decls
   struct winsize winsize;
   int res;
   char* bdrIt; //border
   char* topIt; //top border
   char const* bdrSrc;
   char const* topSrc;
   int len;
   int i, j;
   //initialize terminal
   if ( !termState.status ) {
      res = terminalInitState();
      if ( res ) { return -1; }
   }
   //position
   game->pos.x = 0;
   game->pos.y = 0;
   //get terminal size
   res = ioctl( STDOUT_FILENO, TIOCGWINSZ, &winsize );
   if ( res ) { return -1; }
   //view
   game->view.w = winsize.ws_col / IMS_TILE_SIZE_X - IMS_HUD_SIZE_X;
   game->view.h = winsize.ws_row / IMS_TILE_SIZE_Y - IMS_HUD_SIZE_Y;
   game->view.x = 0;
   game->view.y = 0;

   //allocate border string
   res = winsize.ws_col - winsize.ws_col / IMS_TILE_SIZE_X - IMS_HUD_SIZE_X;
   len = game->view.w * STRLITLEN( IMS_CHAR_LINE_CROSS ) + res * STRLITLEN( IMS_CHAR_LINE_HORIZ ) + 1;
   bdrIt = malloc( len );
   topIt = malloc( len );
   if ( !bdrIt ) { TODO; }
   if ( !topIt ) { TODO; }
   game->view.bdrlen = len;
   game->view.bdrstr = bdrIt;
   game->view.topstr = topIt;
   //initialize border string
   static_assert( sizeof( TILEBDR ) == sizeof( TILETOP ), "code currently assumes that the tile border and tile top border are the same size in bytes" );
   //newline
   *bdrIt = '\n';
   *topIt = '\n';
   ++bdrIt;
   ++topIt;
   --len;
   //full tiles
   j = game->view.w;
   while ( j-- ) {
      bdrSrc = TILEBDR;
      topSrc = TILEBDR;
      i = STRLITLEN( TILEBDR );
      while ( i-- ) {
         *bdrIt = *bdrSrc;
         *topIt = *topSrc;
         ++bdrIt;
         ++topIt;
         ++bdrSrc;
         ++topSrc;
         --len;
      }
   }
   //extra part of a tile
   bdrSrc = TILEBDR;
   topSrc = TILETOP;
   assert( len < STRLITLEN( TILEBDR ) );
   while ( len-- ) {
      *bdrIt = *bdrSrc;
      *topIt = *topSrc;
      ++bdrIt;
      ++topIt;
      ++bdrSrc;
      ++topSrc;
   }
   TODO;
   //return
   return 0;
}
int ims_View_render( ims_Game* game ) {
   //var decls
   int fd;
   i64 res;
   i32 row, col;
   i32 h, w;
   i32 idx;
   ims_Tile* tile;
   ims_Tile* it;
   char* bdrstr;
   i32   bdrlen;
   char ch;
   //asserts
   assert( game );
   //get initial values
   fd = game->outfd;
   h = game->view.h;
   w = game->view.w;
   bdrstr = game->view.bdrstr;
   bdrlen = game->view.bdrlen;
   //asserts
   assert( w );
   assert( h );

   //reset cursor position
   res = FDWRITELIT( fd, "\x1b[H" );
   if ( res != STRLITLEN( "\x1b[H" ) ) { TODO; }

   //draw HUD
   res = fdwrite( fd, game->view.hud.str, game->view.hud.len );
   if ( res != game->view.hud.len ) { TODO; }

   //draw board
   tile = ims_Game_getTileOne( game );
   row = h;
   col = w;
   do { //process rows
      //top border
      res = fdwrite( fd, bdrstr, bdrlen );
      if ( res != bdrlen ) { TODO; }
      //labels
      it = tile;
      do { //process columns
         switch( tile->state ) {
            case IMS_TILE_STATE_HIDDEN:
               idx = IMS_IDX_HIDE;
               break;
            case IMS_TILE_STATE_MARKED:
               idx = IMS_IDX_MARK;
               break;
            case IMS_TILE_STATE_REVEAL:
               if ( !~tile->mines ) {
                  idx = IMS_IDX_MINE;
               }
               else {
                  idx = tile->mines;
               }
               break;
         }
         res = fdwrite( fd, ims_strArr[ idx ], ims_lenArr[ idx ] );
         if ( res != ims_lenArr[ idx ] ) { TODO; }
      } while ( --col );
      //TODO: possible trailing IMS_CHAR_LINE_VERTI
   } while ( --row );
   //TODO: possible traling top border
}
int ims_View_reinitHUD( ims_Game* game ) {
   //var decls
   i32   w;
   i64   x;
   i64   y;
   u64   tilesCleared;
   u8    xlen;
   u8    ylen;
   u8    tlen;
   u8    nlen;
   u8    lines; //number of lines for the HUD (not including the boundary between HUD and board)
   u8    pad;
   i32   len;
   char* dest;
   u8    i;
   //asserts
   assert( game );
   //free old hud.str
   free( game->view.hud.str );
   game->view.hud.str = 0;
   //init
   w = game->view.w;
   x = game->view.x;
   y = game->view.y;
   tilesCleared = game->revTileCount;
   //calculate length of number strings
   xlen = calcIntStrLen_i( x );
   ylen = calcIntStrLen_i( y );
   tlen = calcIntStrLen_u( tilesCleared );
   if ( xlen + ylen + 12 > w ) { //" x = %d[PAD]\n y = %d[PAD]"
      lines = 3; //x, y, and score on different lines
      nlen = ylen > xlen ? ylen : xlen; //x and y aligned to have digits of equal magnitude on the same column
      pad = w - nlen - 5; //padding between the coordinates and the end of the line
   }
   else if ( xlen + ylen + tlen + 27 > w ) { //" x = %d; y = %d[PAD]\n %d lines cleared "
      lines = 2; //x and y on one lines, score on another
      pad = w - xlen - ylen - 11;
   }
   else {
      lines = 1;
   }
   //calculate size of string
   len = lines * ( w + 1 /*for the newlines*/ ) + STRLITLEN( TILETOP );
   //allocate string
   dest = malloc( len );
   if ( !dest ) { TODO; }
   //set view
   game->view.hud.len = len;
   game->view.hud.str = dest;
   game->view.hud.h = lines + 1;

   //print coordinates
   dest = printCoord( dest, x, 'x', lines, 2, xlen, ylen, pad );
   dest = printCoord( dest, y, 'y', lines, 1, ylen, xlen, pad );
   //print tiles cleared - TODO: right-justify
   *dest++ = ' ';
   dest = intToStr_u( dest, tilesCleared );
   *dest++ = ' ';
   *dest++ = 't';
   *dest++ = 'i';
   *dest++ = 'l';
   *dest++ = 'e';
   *dest++ = 's';
   *dest++ = ' ';
   *dest++ = 'c';
   *dest++ = 'l';
   *dest++ = 'e';
   *dest++ = 'a';
   *dest++ = 'r';
   *dest++ = 'e';
   *dest++ = 'd';
   *dest++ = ' ';
   //copy top border (starts with newline)
   memcpy( dest, game->view.topstr, game->view.bdrlen );
   dest += game->view.bdrlen;
}

char* printCoord( char* dest, i64 coord, char label, u8 lines, u8 lineThresh, u8 lenSelf, u8 lenOther, u8 pad ) {
   //var decls
   u8 i;
   //print label
   *dest++ = ' ';
   *dest++ = label;
   *dest++ = ' ';
   *dest++ = '=';
   *dest++ = ' ';
   //align coordinate
   if ( lines == 1 && lenOther > lenSelf ) {
      i = lenOther - lenSelf;
      do {
         *dest++ = ' ';
      } while ( --i );
   }
   //print coordinate
   dest = intToStr_i( dest, coord );
   //delimit
   if ( lines > lineThresh ) {
      //pad
      i = pad;
      do {
         *dest++ = ' ';
      } while ( --i );
      //newline
      *dest++ = '\n';
   }
   else {
      *dest++ = ';';
   }
   //return
   return dest;
}

//calculate length of the base-10 string for an unsigned int with commas as thousands separators
u8 calcIntStrLen_u( u64 n ) {
   double x     = (double)n + 1;
   double tens  = log10( x ); //log_{10}( n + 1 )
   double thous = tens / 3.0 - 1; //log_{1000}( n + 1 ) - 1
   double resf  = ceil( tens ) + ceil( thous );
   int    res   = (int)res;
   return res > 1 ? res : 1;
}
//calculate length of the base-10 string for a signed int with commas as thousands separators
u8 calcIntStrLen_i( i64 n ) {
   u64 absn  = n < 0 ? -n : n;
   int len_u = calcIntStrLen_u( absn );
   return len_u + ( n < 0 );
}

#endif
