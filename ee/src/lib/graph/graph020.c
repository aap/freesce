/*
 * libgraph - graph020.o
 *
 * Reverse engineered from scelibs/graph020.o.
 */

#include "libgraph_i.h"

/*
 * IMR is the GS interrupt mask.  These are thin wrappers over the kernel
 * calls; the i-prefixed pair is for use from an interrupt handler.
 */
uint64_t
sceGsPutIMR(uint64_t imr)
{
	uint64_t old = GsGetIMR();

	GsPutIMR(imr);
	return old;
}
