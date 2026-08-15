/* close: the only descriptors are the three standard ones, and they do not
 * close.  SCE returns -1 without setting errno. */
#include "libkernl.h"

int
close(int fd)
{
	(void)fd;
	return -1;
}
