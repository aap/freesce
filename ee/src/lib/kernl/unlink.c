/* unlink: no file system behind the newlib backend -- see open.c. */
#include "libkernl.h"
#include <errno.h>

int
unlink(const char *path)
{
	(void)path;
	errno = EIO;
	return -1;
}
