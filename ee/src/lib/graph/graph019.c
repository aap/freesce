/*
 * libgraph - graph019.o
 *
 * Reverse engineered from scelibs/graph019.o.
 */

#include "libgraph_i.h"

/*
 * Install or remove the vertical-blank callback.  Returns the previous one.
 *
 * Passing 0 tears the handler down.  Passing a function replaces any handler
 * already installed -- note the removal is skipped when there was none, but
 * the teardown path removes unconditionally.
 */
int *
sceGsSyncVCallback(int (*func)(int))
{
	sceGsGParam *gp = sceGsGetGParam();
	int (*old)(int) = gp->sceGsVSCfunc;

	if (func == 0) {
		DisableIntc(INTC_VBLANK_S);
		RemoveIntcHandler(INTC_VBLANK_S, gp->sceGsVSCid);
		gp->sceGsVSCfunc = 0;
		gp->sceGsVSCid = 0;
	} else {
		if (old) {
			DisableIntc(INTC_VBLANK_S);
			RemoveIntcHandler(INTC_VBLANK_S, gp->sceGsVSCid);
		}
		gp->sceGsVSCfunc = func;
		gp->sceGsVSCid = AddIntcHandler(INTC_VBLANK_S, func, -1);
		EnableIntc(INTC_VBLANK_S);
	}
	return (int *)old;
}
