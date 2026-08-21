/* iDisableDmac: mask a DMAC channel.
 *
 * Interrupt-context flavour: already inside a handler, so there is nothing
 * to bracket -- just the call and the sync SCE emits after it. */
#include "libkernl.h"
#include "eekernel.h"

int
iDisableDmac(int a)
{
	int r;

	r = _iDisableDmac(a);
	__asm__ volatile("sync" ::: "memory");
	return r;
}
