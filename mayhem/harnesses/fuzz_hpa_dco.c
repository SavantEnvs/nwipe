/* HPA/DCO detection: hpa_dco_status() (src/hpa_dco.c) runs `hdparm --verbose -N <dev>` and
 * `hdparm --verbose --dco-identify <dev>` through popen() and parses their text output to work out
 * the drive's real and reported sector counts. The harness puts a stand-in `hdparm` first on PATH
 * that prints the fuzz input, so the parser sees attacker-shaped hdparm output.
 *
 * Input: byte 0 = device bus, byte 1 = device type (nwipe_device_t), then the `-N` output, a NUL
 * byte, then the `--dco-identify` output. The fake hdparm and its two output files live in a
 * private mkdtemp() directory under $TMPDIR; both files are rewritten for every input. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "nwipe.h"
#include "context.h"
#include "hpa_dco.h"

void nwipe_harness_reset_log( void );

static char dir[4096];
static char hpa_path[4200];
static char dco_path[4200];

static void write_file( const char* path, const uint8_t* data, size_t size )
{
    FILE* f = fopen( path, "wb" );
    if( !f )
        abort();
    if( size && fwrite( data, 1, size, f ) != size )
        abort();
    fclose( f );
}

int LLVMFuzzerInitialize( int* argc, char*** argv )
{
    (void) argc;
    (void) argv;
    const char* tmp = getenv( "TMPDIR" );
    snprintf( dir, sizeof( dir ), "%s/nwipe-hdparm-XXXXXX", tmp && *tmp ? tmp : "/tmp" );
    if( !mkdtemp( dir ) )
        abort();
    snprintf( hpa_path, sizeof( hpa_path ), "%s/hpa.out", dir );
    snprintf( dco_path, sizeof( dco_path ), "%s/dco.out", dir );

    char script[4300];
    snprintf( script, sizeof( script ), "%s/hdparm", dir );
    FILE* f = fopen( script, "w" );
    if( !f )
        abort();
    fprintf( f,
             "#!/bin/sh\n"
             "case \"$*\" in\n"
             "  *--dco-identify*) cat '%s' ;;\n"
             "  *) cat '%s' ;;\n"
             "esac\n",
             dco_path,
             hpa_path );
    fclose( f );
    chmod( script, 0755 );

    const char* path = getenv( "PATH" );
    size_t n = strlen( dir ) + ( path ? strlen( path ) : 0 ) + 2;
    char* newpath = malloc( n );
    snprintf( newpath, n, "%s:%s", dir, path ? path : "/usr/bin:/bin" );
    setenv( "PATH", newpath, 1 );
    free( newpath );
    return 0;
}

int LLVMFuzzerTestOneInput( const uint8_t* data, size_t size )
{
    if( size < 2 )
        return -1;
    int bus = data[0] % ( NWIPE_DEVICE_MMC + 1 );
    int type = data[1] % ( NWIPE_DEVICE_MMC + 1 );
    data += 2;
    size -= 2;
    const uint8_t* sep = memchr( data, 0, size );
    size_t hpa_len = sep ? (size_t) ( sep - data ) : size;
    write_file( hpa_path, data, hpa_len );
    if( sep )
        write_file( dco_path, sep + 1, size - hpa_len - 1 );
    else
        write_file( dco_path, data, 0 );

    nwipe_context_t* c = calloc( 1, sizeof( *c ) );
    if( !c )
        return 0;
    /* A path that is not a device: the SG_IO fallback in nwipe_read_dco_real_max_sectors() fails
     * cleanly, so only the hdparm text drives the result. */
    c->device_name = "/dev/null-nwipe";
    c->device_bus = bus;
    c->device_type = type;
    c->device_sector_size = 512;
    c->device_phys_sector_size = 4096;
    c->device_size = 1000204886016ULL;
    c->device_size_in_sectors = c->device_size / 512;
    c->device_size_in_512byte_sectors = c->device_size / 512;
    hpa_dco_status( c );
    free( c );
    nwipe_harness_reset_log();
    return 0;
}
