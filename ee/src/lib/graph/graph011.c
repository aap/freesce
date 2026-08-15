/*
 * libgraph - graph011.o
 *
 * Reverse engineered from scelibs/graph011.o.
 */

#include "libgraph_i.h"

/*
 * mode is not used.
 *
 * NB: the original only returns a value in interlaced mode -- the
 * non-interlaced paths fall off the end of the function and hand back
 * whatever VSync()/VSync2() happened to leave in v0.  Reproduced as-is; add
 * a "return 0;" at the end if you would rather have it defined.
 */
int
sceGsSyncV(int mode)
{
	sceGsGParam *gp = sceGsGetGParam();
	long csr;

	if (gp->sceGsVSCfunc == 0) {
		VSync();
		if (gp->sceGsInterMode == SCE_GS_INTERLACE)
			return (*GS_CSR >> GS_CSR_FIELD_O) & 1;
	} else {
		csr = VSync2();
		if (gp->sceGsInterMode == SCE_GS_INTERLACE)
			return (csr >> GS_CSR_FIELD_O) & 1;
	}
}
