/* iEnableDmac: unmask a DMAC channel.
 *
 * Interrupt-context flavour: already inside a handler, so there is nothing
 * to bracket -- just the call and the sync SCE emits after it. */
#include "libkernl.h"
#include "eekernel.h"

int
iEnableDmac(int a)
{
	int r;

	r = _iEnableDmac(a);
	__asm__ volatile("sync" ::: "memory");
	return r;
}
