/* InitMainThread: main-thread setup syscall (60), stub on SKY. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

/* SKY sim has 16MB of main RAM (interp.c: MEM_SIZE (16 << 20)); the
 * TLB maps 0-32MB but the top half is unbacked.  Stack sits just under
 * 16MB, growing down. */
#define SKY_STACK 0x00ff8000

int InitMainThread(unsigned gp, void *stack, int stack_size,
		   void *args, void *root)
{
	(void)gp;
	(void)stack;
	(void)stack_size;
	(void)args;
	(void)root;
	return SKY_STACK;
}

#else

int InitMainThread(unsigned gp, void *stack, int stack_size,
		   void *args, void *root)
{
	int sp;

	__asm__ volatile(
		"move $4, %1\n\t"
		"move $5, %2\n\t"
		"move $6, %3\n\t"
		"move $7, %4\n\t"
		"move $8, %5\n\t"
		"li $3, 60\n\t"
		"syscall\n\t"
		"move %0, $2"
		: "=r"(sp)
		: "r"(gp), "r"(stack), "r"(stack_size), "r"(args), "r"(root)
		: "$2", "$3", "$4", "$5", "$6", "$7", "$8");
	return sp;
}

#endif
