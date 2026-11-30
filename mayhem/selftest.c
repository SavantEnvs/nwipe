/* Known-answer tests for nwipe's drive-string handling (src/miscellaneous.c, src/device.c), built
 * by mayhem/build.sh with normal flags against the oracle build and run by mayhem/test.sh.
 * Prints one "PASS <name>" / "FAIL <name> got=<value>" line per case. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned long long u64;
u64 str_ascii_number_to_ll( char* );
void fix_endian_model_names( char* model );
void remove_ATA_prefix( char* );
char* trim( char* );
void strip_CR_LF( char* );
void replace_non_alphanumeric( char*, char );
void strlower( char* );
const char* skip_whitespace( const char* );

static int failed;

static void check_str( const char* name, const char* got, const char* want )
{
    if( got && strcmp( got, want ) == 0 )
        printf( "PASS %s\n", name );
    else
    {
        printf( "FAIL %s got=[%s] want=[%s]\n", name, got ? got : "(null)", want );
        failed++;
    }
}

static void model( const char* name, const char* in, const char* want )
{
    char* buf = strdup( in );
    remove_ATA_prefix( buf );
    fix_endian_model_names( buf );
    check_str( name, buf, want );
    free( buf );
}

int main( void )
{
    char b[64];
    model( "endian_samsung", "ASSMNU G MH61H0 C", "SAMSUNG HM160HC " );
    model( "endian_wdc", "ATA DW CDW5200EBVS", "WDC WD2500BESV" );
    model( "endian_untouched", "Samsung SSD 870", "Samsung SSD 870" );
    model( "ata_prefix", "ATA ST1000DM003", "ST1000DM003" );

    strcpy( b, "max sectors   = 1953525168/1953525168, HPA is disabled" );
    snprintf( b, sizeof b, "%llu", str_ascii_number_to_ll( b ) );
    check_str( "ascii_number", b, "1953525168" );

    strcpy( b, "   serial 42  \t" );
    check_str( "trim", trim( b ), "serial 42" );

    strcpy( b, "WD-123\r\n" );
    strip_CR_LF( b );
    check_str( "strip_cr_lf", b, "WD-123  " );

    strcpy( b, "a/b c:d" );
    replace_non_alphanumeric( b, '_' );
    check_str( "replace_non_alnum", b, "a_b_c_d" );

    strcpy( b, "WDC WD20" );
    strlower( b );
    check_str( "strlower", b, "wdc wd20" );

    check_str( "skip_whitespace", skip_whitespace( " \t x y" ), "x y" );
    return failed ? 1 : 0;
}
