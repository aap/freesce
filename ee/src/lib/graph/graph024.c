/*
 * libgraph - graph024.o
 *
 * Reverse engineered from scelibs/graph024.o.
 */

#include "libgraph_i.h"

int
sceGsSetDefTexEnv2(sceGsTexEnv2 *tp, short flush, short tbp0, short tbw,
                   short psm, short w, short h, short tfx, short cbp,
                   short cpsm, short cld, short filter)
{
	GSREG(tp->texflush) = 0;
	tp->texflushaddr = flush ? SCE_GS_TEXFLUSH : GS_NOREG;

	GSREG(tp->tex12) = SCE_GS_SET_TEX1(0, 0, filter & 1, filter, 0, 0, 0);
	tp->tex12addr = SCE_GS_TEX1_2;

	GSREG(tp->tex02) = SCE_GS_SET_TEX0(tbp0, tbw, psm, w, h, 1, tfx,
	                                   cbp, cpsm, 0, 0, cld);
	tp->tex02addr = SCE_GS_TEX0_2;

	GSREG(tp->clamp2) = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
	tp->clamp2addr = SCE_GS_CLAMP_2;

	SYNC();
	return 4;
}
