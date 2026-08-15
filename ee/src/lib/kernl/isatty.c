/* isatty: every descriptor freesce hands out is the TTY. */
#include "libkernl.h"

int
isatty(int fd)
{
	(void)fd;
	return 1;
}
