/* SetHeap: heap-limit query syscall (123), used by glue.c's sbrk().
 * Not part of any public header; klib.o exports it anyway.
 *
 * Two arguments in the reference disassembly (glue.o's sbrk zeroes a1
 * before the call, though nothing in this wrapper -- or presumably the
 * kernel side -- does anything with it): the second is passed through
 * untouched, same as the kernel-bound first, so there is nothing for
 * the wrapper itself to do with it beyond accepting it into the call. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int SetHeap(int flag, void *unused)
{
	(void)flag; (void)unused;
	return 0;
}

#else

int SetHeap(int flag, void *unused)
{
	int r;

	(void)unused;
	__asm__ volatile(
		"move $4, %1\n\t"
		"li $3, 123\n\t"
		"syscall\n\t"
		"move %0, $2"
		: "=r"(r)
		: "r"(flag)
		: "$2", "$3", "$4");
	return r;
}

#endif
