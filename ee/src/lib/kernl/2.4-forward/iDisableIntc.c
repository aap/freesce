/* iDisableIntc: mask an INTC source.
 *
 * Interrupt-context flavour: already inside a handler, so there is nothing
 * to bracket -- just the call and the sync SCE emits after it. */
#include "libkernl.h"
#include "eekernel.h"

int
iDisableIntc(int a)
{
	int r;

	r = _iDisableIntc(a);
	__asm__ volatile("sync" ::: "memory");
	return r;
}
