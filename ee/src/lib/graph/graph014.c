/*
 * libgraph - graph014.o
 *
 * Reverse engineered from scelibs/graph014.o.
 */

#include "libgraph_i.h"

/*
 * Fill in an alpha environment: ALPHA_1, PABE, TEXA and FBA_1.
 *
 * The blend function is the usual (Cs-Cd)*As+Cd.  Returns the number of GS
 * registers written, which is what the caller puts in the GIFtag NLOOP.
 */
int
sceGsSetDefAlphaEnv(sceGsAlphaEnv *ap, short pabe)
{
	GSREG(ap->alpha1) = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
	ap->alpha1addr = SCE_GS_ALPHA_1;
	GSREG(ap->pabe) = SCE_GS_SET_PABE(pabe);
	ap->pabeaddr = SCE_GS_PABE;
	GSREG(ap->texa) = SCE_GS_SET_TEXA(0x7f, 1, 0x81);
	ap->texaaddr = SCE_GS_TEXA;
	GSREG(ap->fba1) = SCE_GS_SET_FBA(0);
	ap->fba1addr = SCE_GS_FBA_1;
	SYNC();
	return 4;
}
