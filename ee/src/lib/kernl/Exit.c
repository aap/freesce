/* Exit: process exit (syscall 4); SKY monitor halt on the simulator. */
#include "eekernel.h"

__attribute__((noreturn)) void Exit(int n)
{
#ifdef FREESCE_SKY_STUBS
	/* SKY monitor halt (break 0xffff0); the code rides in $4.
	 *
	 * Spelled as the two 10-bit halves the instruction actually has:
	 * ee-gcc 2.9's assembler takes a single 20-bit operand, binutils 15
	 * does not and wants `break code1,code2'. Both encode 0x03fffc0d,
	 * so this is the same instruction in a spelling both accept. */
	__asm__ volatile("break 0x3ff,0x3f0" ::: "memory");
	for (;;)
		;
#else
	__asm__ volatile("move $4, %0\n\tli $3, 4\n\tsyscall"
			 : : "r"(n) : "$3", "$4", "$5", "$6", "$7");
	for (;;)
		;
#endif
}
