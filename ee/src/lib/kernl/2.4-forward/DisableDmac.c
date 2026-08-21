/* DisableDmac: mask a DMAC channel.
 *
 * The kernel call is bracketed by DIntr/EIntr so it cannot be interrupted
 * half way, and the previous interrupt state is restored rather than
 * assumed -- SCE does exactly this in intr.o. */
#include "libkernl.h"
#include "eekernel.h"

int
DisableDmac(int a)
{
	int en, r;

	en = DIntr();
	r = _DisableDmac(a);
	__asm__ volatile("sync" ::: "memory");
	if(en)
		EIntr();
	return r;
}
