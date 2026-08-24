/*
 * libgraph - graph001.o
 *
 * Reverse engineered from scelibs/graph001.o.  sceGsResetGraph/
 * sceGsGetGParam themselves are byte-identical between 2.4 and 3.0.3 --
 * the version string is the only difference at this vintage.
 */

#include "libgraph_i.h"

/*
 * The ERX library-info tag.  Nothing references it, so a compiler newer than
 * the SDK's drops it unless told to keep it -- and it has to stay, because it
 * is what identifies the module.
 */
#if defined(__GNUC__) && __GNUC__ >= 4
__attribute__((used))
#endif
static char __ps2_libinfo__[16] = "PsIIlibgraph2500";

/*
 * mode 0 resets the GS and reprograms the CRT.
 * mode 1 only flushes the GS.
 * mode 5 reprograms the CRT but leaves the GS and the vsync callback alone.
 * Anything else does nothing at all.
 */
void
sceGsResetGraph(short mode, short inter, short omode, short ffmode)
{
	sceGsGParam *gp;

	switch (mode) {
	case 0:
		gp = sceGsGetGParam();
		*GS_CSR = GS_CSR_RESET_M;
		gp->sceGsInterMode = inter;
		gp->sceGsOutMode = omode;
		gp->sceGsVersion = (*GS_CSR >> GS_CSR_REV_O) & 0xff;
		GsPutIMR(0xff00);
		gp->sceGsFFMode = ffmode != 0;
		if (gp->sceGsVSCfunc) {
			DisableIntc(INTC_VBLANK_S);
			RemoveIntcHandler(INTC_VBLANK_S, gp->sceGsVSCid);
			gp->sceGsVSCid = 0;
			gp->sceGsVSCfunc = 0;
		}
		SetGsCrt(inter & 1, omode & 0xff, ffmode & 1);
		break;

	case 1:
		*GS_CSR = GS_CSR_FLUSH_M;
		break;

	case 5:
		gp = sceGsGetGParam();
		gp->sceGsInterMode = inter;
		gp->sceGsOutMode = omode;
		gp->sceGsVersion = (*GS_CSR >> GS_CSR_REV_O) & 0xff;
		gp->sceGsFFMode = ffmode != 0;
		SetGsCrt(inter & 1, omode & 0xff, ffmode & 1);
		break;
	}
}
sceGsGParam *
sceGsGetGParam(void)
{
	static sceGsGParam gp = {
		SCE_GS_INTERLACE,	/* sceGsInterMode */
		SCE_GS_NTSC,		/* sceGsOutMode   */
		SCE_GS_FRAME,		/* sceGsFFMode    */
		3,			/* sceGsVersion   */
		0,			/* sceGsVSCfunc   */
		0			/* sceGsVSCid     */
	};

	return &gp;
}
