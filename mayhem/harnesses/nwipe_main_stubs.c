/* Definitions normally provided by src/nwipe.c (which holds main() and so is not linked into the
 * harnesses), plus a helper that frees nwipe's in-memory log after each input so log lines from
 * one input never accumulate into the next. */
#include <stdlib.h>

int terminate_signal;
int user_abort;
int global_wipe_status;
void* global_nwipe_thread_data_ptr;

extern char** log_lines;
extern int log_current_element;
extern int log_elements_allocated;
extern int log_elements_displayed;

int cleanup( void ) { return 0; }

void nwipe_harness_reset_log( void )
{
    for( int i = 0; i < log_elements_allocated; i++ )
        free( log_lines[i] );
    free( log_lines );
    log_lines = NULL;
    log_current_element = 0;
    log_elements_allocated = 0;
    log_elements_displayed = 0;
}
