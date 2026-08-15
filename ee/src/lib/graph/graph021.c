/*
 * libgraph - graph021.o
 *
 * Reverse engineered from scelibs/graph021.o.
 */

#include "libgraph_i.h"

/*
 * Derive XYOFFSET_1 from the scissor already in the draw environment, so that
 * (centerx, centery) lands in the middle of the drawing area.  Offsets are in
 * 1/16 pixel units, hence the *16.
 *
 * halfoff shifts Y down by half a pixel and Y only -- that is the correction
 * for drawing the second field in interlaced FIELD mode.
 */
void
sceGsSetHalfOffset(sceGsDrawEnv1 *draw, short centerx, short centery, short halfoff)
{
	uint32_t w = draw->scissor1.SCAX1 + 1;
	uint32_t h = draw->scissor1.SCAY1 + 1;
	long ofx = ((long)centerx - w / 2) * 16;
	long ofy = ((long)centery - h / 2) * 16;

	if (halfoff)
		ofy += 8;
	GSREG(draw->xyoffset1) = SCE_GS_SET_XYOFFSET(ofx, ofy);
}
