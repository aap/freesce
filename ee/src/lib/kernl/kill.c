/* kill: signalling the one process is how newlib's abort() exits. */
#include "libkernl.h"
#include "eekernel.h"

int
kill(int pid, int sig)
{
	if(pid == 1)
		Exit(sig);
	return 0;
}
