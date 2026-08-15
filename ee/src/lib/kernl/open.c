/* open: freesce's newlib backend is the TTY only -- there is no file system
 * behind these stubs.  Files come from the sceOpen() family in libdev, which
 * apps call directly (librw's ps2file.cpp does).  SCE's glue.o does the same
 * thing: EIO, no descriptor. */
#include "libkernl.h"
#include <errno.h>

int
open(const char *path, int flags, int mode)
{
	(void)path; (void)flags; (void)mode;
	errno = EIO;
	return -1;
}
