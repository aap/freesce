/* ExitThread: exit the current thread (syscall 35). */
#include "eekernel.h"

__attribute__((noreturn)) void ExitThread(void)
{
#ifdef FREESCE_SKY_STUBS
	/* SKY monitor halt (break 0xffff0), same two-10-bit-halves spelling
	 * as Exit.c: ee-gcc 2.9's assembler takes the single 20-bit operand,
	 * binutils 15 does not. */
	__asm__ volatile("break 0x3ff,0x3f0" ::: "memory");
	for (;;)
		;
#else
	__asm__ volatile("li $3, 35\n\tsyscall" ::: "$3", "$4", "$5");
	for (;;)
		;
#endif
}
