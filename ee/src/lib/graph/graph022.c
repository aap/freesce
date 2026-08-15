/*
 * libgraph - graph022.o
 *
 * Reverse engineered from scelibs/graph022.o.
 */

#include "libgraph_i.h"

int
sceGsSetDefDrawEnv2(sceGsDrawEnv2 *draw, short psm, short w, short h,
                    short ztest, short zpsm)
{
	short zba;

	GSREG(draw->frame2) = SCE_GS_SET_FRAME(0, ((w + 63) >> 6) & 0x3f,
	                                       psm & 0xf, 0);
	draw->frame2addr = SCE_GS_FRAME_2;

	zba = sceGszbufaddr(psm, w, h);
	GSREG(draw->zbuf2) = SCE_GS_SET_ZBUF(zba, zpsm & 0xf, ztest ? 0 : 1);
	draw->zbuf2addr = SCE_GS_ZBUF_2;

	GSREG(draw->xyoffset2) = SCE_GS_SET_XYOFFSET((2048 - (w >> 1)) * 16,
	                                             (2048 - (h >> 1)) * 16);
	draw->xyoffset2addr = SCE_GS_XYOFFSET_2;

	GSREG(draw->scissor2) = SCE_GS_SET_SCISSOR(0, w - 1, 0, h - 1);
	draw->scissor2addr = SCE_GS_SCISSOR_2;

	draw->prmodecont.AC = 1;
	draw->prmodecontaddr = SCE_GS_PRMODECONT;

	draw->colclamp.CLAMP = 1;
	draw->colclampaddr = SCE_GS_COLCLAMP;

	draw->dthe.DTHE = (psm & 2) != 0;
	draw->dtheaddr = SCE_GS_DTHE;

	if (ztest)
		GSREG(draw->test2) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, ztest & 3);
	else
		GSREG(draw->test2) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	draw->test2addr = SCE_GS_TEST_2;

	SYNC();
	return 8;
}
