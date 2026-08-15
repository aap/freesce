/* _InitSys: kernel environment initialisation.
 *
 * On real hardware this installs kernel patches that are undocumented
 * internals; a faithful free replacement needs more research, so both
 * flavours are currently no-ops.  On SKY there is nothing below us. */
#include "libkernl.h"

void _InitSys(void)
{
}
