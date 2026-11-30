/* Stand-ins for the libparted calls referenced by src/device.c and src/logging.c.
 *
 * Why: Debian trixie's libparted.so.2 (3.6-5+deb13u1) trips AddressSanitizer in its own load-time
 * constructor (heap-buffer-overflow in strchr called from libparted's init, before main), so ANY
 * ASan binary linked with -lparted aborts before the first input. The harnesses never scan or open
 * a block device, so libparted is replaced here; reaching any of these except the version string
 * means a harness went somewhere it should not, hence abort(). */
#include <stdlib.h>
#include <parted/parted.h>

const char* ped_get_version( void ) { return "harness-stub"; }
void ped_device_probe_all( void ) { abort(); }
PedDevice* ped_device_get_next( const PedDevice* dev ) { (void) dev; abort(); }
PedDevice* ped_device_get( const char* name ) { (void) name; abort(); }
int ped_device_open( PedDevice* dev ) { (void) dev; abort(); }
int ped_device_close( PedDevice* dev ) { (void) dev; abort(); }
int ped_device_is_busy( PedDevice* dev ) { (void) dev; abort(); }
