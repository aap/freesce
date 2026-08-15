/* fstat: newlib's stdio asks before it decides how to buffer a stream, and
 * every descriptor here is the TTY, so report a character device.
 *
 * SCE writes only st_mode and one other word, leaving the rest of the
 * caller's struct as it found it; freesce zeroes the whole thing first,
 * which is the same answer with no uninitialised fields in it. */
#include "libkernl.h"
#include <sys/stat.h>
#include <string.h>

int
fstat(int fd, struct stat *st)
{
	(void)fd;
	memset(st, 0, sizeof(*st));
	st->st_mode = S_IFCHR;
	return 0;
}
