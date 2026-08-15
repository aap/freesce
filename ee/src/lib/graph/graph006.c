/*
 * libgraph - graph006.o
 *
 * Reverse engineered from scelibs/graph006.o.
 */

#include "libgraph_i.h"

/*
 * Build a default drawing environment: FRAME_1, ZBUF_1, XYOFFSET_1,
 * SCISSOR_1, PRMODECONT, COLCLAMP, DTHE and TEST_1 -- eight registers, which
 * is the return value.
 *
 * The GS drawing area is 4096x4096 with the visible window centred on it,
 * hence the 2048 origin.  Dithering is switched on for the 16-bit formats
 * (the ones with bit 1 set in psm), and with ztest off the Z buffer is left
 * write-masked and the depth test set to ALWAYS.
 */
int
sceGsSetDefDrawEnv(sceGsDrawEnv1 *draw, short psm, short w, short h,
                   short ztest, short zpsm)
{
	short zba;

	GSREG(draw->frame1) = SCE_GS_SET_FRAME(0, ((w + 63) >> 6) & 0x3f,
	                                       psm & 0xf, 0);
	draw->frame1addr = SCE_GS_FRAME_1;

	zba = sceGszbufaddr(psm, w, h);
	GSREG(draw->zbuf1) = SCE_GS_SET_ZBUF(zba, zpsm & 0xf, ztest ? 0 : 1);
	draw->zbuf1addr = SCE_GS_ZBUF_1;

	GSREG(draw->xyoffset1) = SCE_GS_SET_XYOFFSET((2048 - (w >> 1)) * 16,
	                                             (2048 - (h >> 1)) * 16);
	draw->xyoffset1addr = SCE_GS_XYOFFSET_1;

	GSREG(draw->scissor1) = SCE_GS_SET_SCISSOR(0, w - 1, 0, h - 1);
	draw->scissor1addr = SCE_GS_SCISSOR_1;

	draw->prmodecont.AC = 1;
	draw->prmodecontaddr = SCE_GS_PRMODECONT;

	draw->colclamp.CLAMP = 1;
	draw->colclampaddr = SCE_GS_COLCLAMP;

	draw->dthe.DTHE = (psm & 2) != 0;
	draw->dtheaddr = SCE_GS_DTHE;

	if (ztest)
		GSREG(draw->test1) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, ztest & 3);
	else
		GSREG(draw->test1) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	draw->test1addr = SCE_GS_TEST_1;

	SYNC();
	return 8;
}
