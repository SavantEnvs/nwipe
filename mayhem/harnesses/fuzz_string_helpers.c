/* nwipe's string helpers applied to drive- and tool-reported text (src/miscellaneous.c,
 * src/device.c). The first byte selects the helper; the rest is the NUL-terminated string, in an
 * exact-size heap buffer. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned long long u64;
u64 str_ascii_number_to_ll( char* );
void replace_non_alphanumeric( char*, char );
const char* skip_whitespace( const char* );
void strip_CR_LF( char* );
void strlower( char* );
void strupper( char* );
char* trim( char* );
void remove_ATA_prefix( char* );
void nwipe_harness_reset_log( void );

volatile u64 sink;

int LLVMFuzzerTestOneInput( const uint8_t* data, size_t size )
{
    if( size < 1 )
        return -1;
    uint8_t sel = data[0];
    data++;
    size--;
    char* s = malloc( size + 1 );
    if( !s )
        return 0;
    memcpy( s, data, size );
    s[size] = 0;
    switch( sel % 8 )
    {
        case 0: sink = str_ascii_number_to_ll( s ); break;
        case 1: replace_non_alphanumeric( s, '_' ); break;
        case 2: { const char* p = skip_whitespace( s ); sink = p ? (u64) *p : 0; } break;
        case 3: strip_CR_LF( s ); break;
        case 4: strlower( s ); break;
        case 5: strupper( s ); break;
        case 6: { char* p = trim( s ); sink = p ? (u64) strlen( p ) : 0; } break;
        case 7: remove_ATA_prefix( s ); break;
    }
    sink += strlen( s );
    free( s );
    nwipe_harness_reset_log();
    return 0;
}
