/*
 * libgraph - graph026.o
 *
 * Reverse engineered from scelibs/graph026.o.
 */

#include "libgraph_i.h"

void
sceGsSetHalfOffset2(sceGsDrawEnv2 *draw, short centerx, short centery,
                    short halfoff)
{
	uint32_t w = draw->scissor2.SCAX1 + 1;
	uint32_t h = draw->scissor2.SCAY1 + 1;
	long ofx = ((long)centerx - w / 2) * 16;
	long ofy = ((long)centery - h / 2) * 16;

	if (halfoff)
		ofy += 8;
	GSREG(draw->xyoffset2) = SCE_GS_SET_XYOFFSET(ofx, ofy);
}
