/* Drive model string normalisation, as nwipe's check_device() (src/device.c) applies it to the
 * model string libparted reads from the drive: remove_ATA_prefix() then fix_endian_model_names()
 * (src/miscellaneous.c), which un-swaps endian-swapped model names from IDE/USB bridges.
 * The model is passed in an exact-size NUL-terminated heap buffer, like libparted's dev->model. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void remove_ATA_prefix( char* str );
void fix_endian_model_names( char* model );
void nwipe_harness_reset_log( void );

int LLVMFuzzerTestOneInput( const uint8_t* data, size_t size )
{
    char* model = malloc( size + 1 );
    if( !model )
        return 0;
    memcpy( model, data, size );
    model[size] = 0;
    remove_ATA_prefix( model );
    fix_endian_model_names( model );
    free( model );
    nwipe_harness_reset_log();
    return 0;
}
