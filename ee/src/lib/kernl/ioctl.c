/* ioctl: nothing to control.  SCE returns -1 without setting errno. */
#include "libkernl.h"

int
ioctl(int fd, int req, void *arg)
{
	(void)fd; (void)req; (void)arg;
	return -1;
}
