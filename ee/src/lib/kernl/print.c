/* print: raw string-out syscall (117), used by glue.c's putnum().
 * Not part of any public header; klib.o exports it anyway. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

void print(const char *s)
{
	(void)s;
}

#else

void print(const char *s)
{
	__asm__ volatile(
		"move $4, %0\n\t"
		"li $3, 117\n\t"
		"syscall"
		:
		: "r"(s)
		: "$2", "$3", "$4");
}

#endif
