/*
 * libgraph - graph013.o
 *
 * Reverse engineered from scelibs/graph013.o.
 */

#include "libgraph_i.h"

int
sceGsSetDefTexEnv(sceGsTexEnv *tp, short flush, short tbp0, short tbw,
                  short psm, short w, short h, short tfx, short cbp,
                  short cpsm, short cld, short filter)
{
	GSREG(tp->texflush) = 0;
	tp->texflushaddr = flush ? SCE_GS_TEXFLUSH : GS_NOREG;

	GSREG(tp->tex11) = SCE_GS_SET_TEX1(0, 0, filter & 1, filter, 0, 0, 0);
	tp->tex11addr = SCE_GS_TEX1_1;

	GSREG(tp->tex01) = SCE_GS_SET_TEX0(tbp0, tbw, psm, w, h, 1, tfx,
	                                   cbp, cpsm, 0, 0, cld);
	tp->tex01addr = SCE_GS_TEX0_1;

	GSREG(tp->clamp1) = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
	tp->clamp1addr = SCE_GS_CLAMP_1;

	SYNC();
	return 4;
}
