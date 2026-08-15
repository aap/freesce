/*
 * libgraph - graph007.o
 *
 * Reverse engineered from scelibs/graph007.o.
 */

#include "libgraph_i.h"

/*
 * Build a screen-clear packet: a flat-shaded sprite covering (x,y)..(x+w,y+h)
 * at depth z, bracketed by TEST settings so the clear itself ignores the
 * depth test and the caller's test is restored afterwards.  Six registers.
 */
int
sceGsSetDefClear(sceGsClear *cp, short ztest, short x, short y, short w,
                 short h, uint8_t r, uint8_t g, uint8_t b, uint8_t a, uint32_t z)
{
	GSREG(cp->testa) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	cp->testaaddr = SCE_GS_TEST_1;

	GSREG(cp->prim) = SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0,0,0,0,0,0,0,0);
	cp->primaddr = SCE_GS_PRIM;

	GSREG(cp->rgbaq) = SCE_GS_SET_RGBAQ(r, g, b, a, 0x3f800000);
	cp->rgbaqaddr = SCE_GS_RGBAQ;

	GSREG(cp->xyz2a) = SCE_GS_SET_XYZ(x * 16, y * 16, z);
	cp->xyz2aaddr = SCE_GS_XYZ2;

	GSREG(cp->xyz2b) = SCE_GS_SET_XYZ((x + w) * 16, (y + h) * 16, z);
	cp->xyz2baddr = SCE_GS_XYZ2;

	if (ztest)
		GSREG(cp->testb) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, ztest & 3);
	else
		GSREG(cp->testb) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	cp->testbaddr = SCE_GS_TEST_1;

	SYNC();
	return 6;
}
