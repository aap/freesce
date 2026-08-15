/*
 * libgraph - graph009.o
 *
 * Reverse engineered from scelibs/graph009.o.
 */

#include "libgraph_i.h"

/*
 * Assemble a complete double buffer: two display environments, two drawing
 * environments, two GIF tags, and optionally two screen-clear packets.
 *
 * Each half is one GIF packet: tag + 8 drawing registers, or 14 when the
 * clear is included (8 + SetDefClear's 6).  REGS0 is PACKED A+D throughout.
 *
 * The clear rectangle is in GS coordinates, so it is centred on 2048 to match
 * the XYOFFSET that SetDefDrawEnv programs.
 *
 * Finally buffer 1 is placed after buffer 0: disp[1] displays it and draw0
 * renders into it, so the two halves alternate.  In interlaced FIELD mode the
 * two fields share a single buffer, so that fixup is skipped.
 */
void
sceGsSetDefDBuff(sceGsDBuff *dp, short psm, short w, short h, short ztest,
                 short zpsm, short clear)
{
	sceGsGParam *gp = sceGsGetGParam();
	short zba;
	int nloop;

	sceGsSetDefDispEnv(&dp->disp[0], psm, w, h, 0, 0);
	sceGsSetDefDispEnv(&dp->disp[1], psm, w, h, 0, 0);

	sceGsSetDefDrawEnv(&dp->draw0, psm, w, h, ztest, zpsm);
	sceGsSetDefDrawEnv(&dp->draw1, psm, w, h, ztest, zpsm);

	if (clear) {
		sceGsSetDefClear(&dp->clear0, ztest, 2048 - (w >> 1),
		                 2048 - (h >> 1), w, h, 0, 0, 0, 0, 0);
		sceGsSetDefClear(&dp->clear1, ztest, 2048 - (w >> 1),
		                 2048 - (h >> 1), w, h, 0, 0, 0, 0, 0);
	}

	nloop = clear ? 14 : 8;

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
		dp->draw0.frame1.FBP = zba / 2;
	}
}
