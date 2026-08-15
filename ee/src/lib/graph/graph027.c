/*
 * libgraph - graph027.o
 *
 * Reverse engineered from scelibs/graph027.o.
 */

#include "libgraph_i.h"

/*
 * As sceGsSetDefDBuff, but each half carries a context-1 and a context-2
 * drawing environment, so NLOOP is 16 (or 22 with the clear) and there are
 * three FBP fields to point at buffer 1.
 */
void
sceGsSetDefDBuffDc(sceGsDBuffDc *dp, short psm, short w, short h, short ztest,
                   short zpsm, short clear)
{
	sceGsGParam *gp = sceGsGetGParam();
	short zba;
	int nloop;

	sceGsSetDefDispEnv(&dp->disp[0], psm, w, h, 0, 0);
	sceGsSetDefDispEnv(&dp->disp[1], psm, w, h, 0, 0);

	sceGsSetDefDrawEnv(&dp->draw01, psm, w, h, ztest, zpsm);
	sceGsSetDefDrawEnv2(&dp->draw02, psm, w, h, ztest, zpsm);
	sceGsSetDefDrawEnv(&dp->draw11, psm, w, h, ztest, zpsm);
	sceGsSetDefDrawEnv2(&dp->draw12, psm, w, h, ztest, zpsm);

	if (clear) {
		sceGsSetDefClear(&dp->clear0, ztest, 2048 - (w >> 1),
		                 2048 - (h >> 1), w, h, 0, 0, 0, 0, 0);
		sceGsSetDefClear(&dp->clear1, ztest, 2048 - (w >> 1),
		                 2048 - (h >> 1), w, h, 0, 0, 0, 0, 0);
	}

	nloop = clear ? 22 : 16;

	SCE_GIF_CLEAR_TAG(&dp->giftag0);
	SCE_GIF_CLEAR_TAG(&dp->giftag1);

	dp->giftag0.NLOOP = nloop;
	dp->giftag0.EOP = 1;
	dp->giftag0.NREG = 1;
	dp->giftag0.REGS0 = SCE_GIF_PACKED_AD;

	dp->giftag1.NLOOP = nloop;
	dp->giftag1.EOP = 1;
	dp->giftag1.NREG = 1;
	dp->giftag1.REGS0 = SCE_GIF_PACKED_AD;

	zba = sceGszbufaddr(psm, w, h);
	if (!(gp->sceGsInterMode == SCE_GS_INTERLACE
	   && gp->sceGsFFMode == SCE_GS_FIELD)) {
		dp->disp[1].dispfb.FBP = zba / 2;
		dp->draw01.frame1.FBP = zba / 2;
		dp->draw02.frame2.FBP = zba / 2;
	}
}
