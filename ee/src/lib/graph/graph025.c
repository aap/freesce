/*
 * libgraph - graph025.o
 *
 * Reverse engineered from scelibs/graph025.o.
 */

#include "libgraph_i.h"

int
sceGsSetDefAlphaEnv2(sceGsAlphaEnv2 *ap, short pabe)
{
	GSREG(ap->alpha2) = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
	ap->alpha2addr = SCE_GS_ALPHA_2;
	GSREG(ap->pabe) = SCE_GS_SET_PABE(pabe);
	ap->pabeaddr = SCE_GS_PABE;
	GSREG(ap->texa) = SCE_GS_SET_TEXA(0x7f, 1, 0x81);
	ap->texaaddr = SCE_GS_TEXA;
	GSREG(ap->fba2) = SCE_GS_SET_FBA(0);
	ap->fba2addr = SCE_GS_FBA_2;
	SYNC();
	return 4;
}
