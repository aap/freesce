/*
 * libgraph - graph030.o
 *
 * Reverse engineered from scelibs/graph030.o.
 */

#include "libgraph_i.h"

uint64_t
isceGsPutIMR(uint64_t imr)
{
	uint64_t old = iGsGetIMR();

	iGsPutIMR(imr);
	return old;
}
