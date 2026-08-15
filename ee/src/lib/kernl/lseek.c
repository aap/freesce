/* lseek: the TTY does not seek.  SCE returns -1 without setting errno. */
#include "libkernl.h"

int
lseek(int fd, int offset, int whence)
{
	(void)fd; (void)offset; (void)whence;
	return -1;
}
