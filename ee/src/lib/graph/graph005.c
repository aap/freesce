/*
 * libgraph - graph005.o
 *
 * Reverse engineered from scelibs/graph005.o.
 */

#include "libgraph_i.h"

/*
 * Where the Z buffer goes: straight after the frame buffer, in GS page units.
 * A page is 64 pixels wide, and 32 or 64 lines tall depending on whether the
 * pixel format is 16-bit.
 *
 * Interlaced FIELD mode only stores half the lines, so the frame buffer takes
 * half the pages and the Z buffer starts twice as early.
 */
short
sceGszbufaddr(short psm, short w, short h)
{
	sceGsGParam *gp = sceGsGetGParam();
	int fbw = (w + 63) / 64;
	int hpage;

	if (psm & 2)
		hpage = (h + 63) / 64;
	else
		hpage = (h + 31) / 32;

	if (gp->sceGsInterMode == SCE_GS_INTERLACE
	 && gp->sceGsFFMode == SCE_GS_FIELD)
		return fbw * hpage;
	return fbw * hpage * 2;
}
