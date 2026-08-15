/* EndOfHeap: the top of the heap the kernel handed us (syscall 62).
 * sbrk() checks against it; InitHeap() is what sets it. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

void *
EndOfHeap(void)
{
	/* crt0_sky sets up a fixed heap; report the same limit InitHeap saw. */
	extern int _end;
	return (void *)((char *)&_end + 0x100000);
}

#else

void *
EndOfHeap(void)
{
	return (void *)_fs_sc0(62);
}

#endif
