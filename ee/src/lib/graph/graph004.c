/*
 * libgraph - graph004.o
 *
 * Reverse engineered from scelibs/graph004.o.
 */

#include "libgraph_i.h"

/*
 * GS revision 1 keeps BGCOLOR at 0x120000c0 -- the slot later taken by
 * EXTDATA, once EXTBUF/EXTDATA/EXTWRITE were inserted and pushed BGCOLOR
 * out to 0x120000e0.
 */
#define GS_BGCOLOR_REV1	((volatile uint64_t *)(0x120000c0))

void
sceGsPutDispEnv(sceGsDispEnv *disp)
{
	sceGsGParam *gp = sceGsGetGParam();

	if (gp->sceGsVersion == 1) {
		*GS_PMODE = GSREG(disp->pmode);
		*GS_DISPFB1 = GSREG(disp->dispfb);
		*GS_DISPLAY1 = GSREG(disp->display);
		*GS_BGCOLOR_REV1 = GSREG(disp->bgcolor);
	} else {
		*GS_PMODE = GSREG(disp->pmode);
		*GS_SMODE2 = GSREG(disp->smode2);
		*GS_DISPFB2 = GSREG(disp->dispfb);
		*GS_DISPLAY2 = GSREG(disp->display);
		*GS_BGCOLOR = GSREG(disp->bgcolor);
	}
}
