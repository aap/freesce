/* FlushCache: writeback/invalidate the data cache (syscall 0x2b). */
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

void FlushCache(int mode)
{
	(void)mode;
	/* The simulator has no cache to flush. */
}

#else

void FlushCache(int mode)
{
	__asm__ volatile("move $4, %0\n\tli $3, 0x2b\n\tsyscall"
			 : : "r"(mode) : "$3", "$4", "$5", "$6", "$7");
}

#endif
