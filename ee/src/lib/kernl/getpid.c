/* getpid: newlib wants one; there is one process (syscall-free). */
#include "libkernl.h"

int
getpid(void)
{
	return 1;
}
