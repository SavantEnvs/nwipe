/* Bus type / serial detection: nwipe_get_device_bus_type_and_serialno() (src/device.c), which
 * check_device() calls for every drive. It runs `readlink /sys/block/<dev>` and `smartctl -i <dev>`
 * through popen() and parses their text output for the bus type (USB/ATA/NVMe/SAS...), the SSD
 * flag and the serial number. The harness puts stand-in `readlink` and `smartctl` scripts first on
 * PATH that print the fuzz input, so the parser sees attacker-shaped tool output.
 *
 * Input: the readlink output, a NUL byte, then the smartctl -i output. The scripts and their two
 * output files live in a private mkdtemp() directory under $TMPDIR; both files are rewritten for
 * every input. Output buffers are sized as check_device() sizes them. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include "nwipe.h"
#include "context.h"
#include "device.h"

void nwipe_harness_reset_log( void );

static char dir[4096];
static char rl_path[4200];
static char sc_path[4200];

static void write_file( const char* path, const uint8_t* data, size_t size )
{
    FILE* f = fopen( path, "wb" );
    if( !f )
        abort();
    if( size && fwrite( data, 1, size, f ) != size )
        abort();
    fclose( f );
}

static void write_script( const char* name, const char* out )
{
    char script[4300];
    snprintf( script, sizeof( script ), "%s/%s", dir, name );
    FILE* f = fopen( script, "w" );
    if( !f )
        abort();
    fprintf( f, "#!/bin/sh\ncat '%s'\n", out );
    fclose( f );
    chmod( script, 0755 );
}

int LLVMFuzzerInitialize( int* argc, char*** argv )
{
    (void) argc;
    (void) argv;
    const char* tmp = getenv( "TMPDIR" );
    snprintf( dir, sizeof( dir ), "%s/nwipe-smartctl-XXXXXX", tmp && *tmp ? tmp : "/tmp" );
    if( !mkdtemp( dir ) )
        abort();
    snprintf( rl_path, sizeof( rl_path ), "%s/readlink.out", dir );
    snprintf( sc_path, sizeof( sc_path ), "%s/smartctl.out", dir );
    write_script( "readlink", rl_path );
    write_script( "smartctl", sc_path );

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
    const uint8_t* sep = memchr( data, 0, size );
    size_t rl_len = sep ? (size_t) ( sep - data ) : size;
    write_file( rl_path, data, rl_len );
    if( sep )
        write_file( sc_path, sep + 1, size - rl_len - 1 );
    else
        write_file( sc_path, data, 0 );

    char device[] = "/dev/sdz";
    nwipe_device_t bus = NWIPE_DEVICE_UNKNOWN;
    int is_ssd = 0;
    char serial[NWIPE_SERIALNUMBER_LENGTH + 1] = { 0 };
    char sysfs_path[NWIPE_DEVICE_SYSFS_PATH_LENGTH] = { 0 };
    nwipe_get_device_bus_type_and_serialno( device, &bus, &is_ssd, serial, sysfs_path, sizeof( sysfs_path ) );
    nwipe_harness_reset_log();
    return 0;
}
