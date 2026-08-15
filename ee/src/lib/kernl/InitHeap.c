/* InitHeap: heap setup syscall (61), stub on SKY. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int InitHeap(void *end, int size)
{
	(void)end;
	(void)size;
	return 0;
}

#else

int InitHeap(void *end, int size)
{
	int r;

	__asm__ volatile(
		"move $4, %1\n\t"
		"move $5, %2\n\t"
		"li $3, 61\n\t"
		"syscall\n\t"
		"move %0, $2"
		: "=r"(r)
		: "r"(end), "r"(size)
		: "$2", "$3", "$4", "$5");
	return r;
}

#endif
