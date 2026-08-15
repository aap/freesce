/* EIntr: enable interrupts, reporting whether they had already been on. */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
EIntr(void)
{
	/* `ei' on SKY raises a spurious interrupt that lands in the fake
	 * monitor ROM -- see EnableInt.c. */
	return 0;
}

#else

int
EIntr(void)
{
	int was = _fs_eie();
	__asm__ volatile("ei" ::: "memory");
	return was != 0;
}

#endif
