#ifndef IMS_IO_C
#define IMS_IO_C

#include "header/ims.h"

#include <stdlib.h>
#include <assert.h>
#include <termios.h>
#include <unistd.h>
#include <signal.h>
#include <sys/ioctl.h>

#define IMS_TERM_STATUS_UNINIT 0
#define IMS_TERM_STATUS_INIT 1
#define IMS_TERM_STATUS_PLAY 2
#define IMS_TERM_STATUS_SUSP 3
#define IMS_TERM_STATUS_EXIT 4
static struct {
   //current status
   int status;
   //termios state for use in the game
   struct termios gameStdin;
   //termios state before initialization (to be restore atexit)
   struct termios savedStdin;
} termState = { .status = IMS_TERM_STATUS_UNINIT };

void cleanupAtExit();
void termStateSigHandler( int );
int terminalInitState();
int terminalRestoreState();
int terminalSetState();
extern void zqThreadFn( void* );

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
   //return
   return 0;
}

#endif
