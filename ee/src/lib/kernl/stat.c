/* stat: no file system behind the newlib backend -- see open.c. */
#include "libkernl.h"
#include <errno.h>

struct stat;

int
stat(const char *path, struct stat *st)
{
	(void)path; (void)st;
	errno = EIO;
	return -1;
}
