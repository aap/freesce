/* iSyncDCache: SyncDCache from interrupt context.  Same simplification --
 * see SyncDCache.c. */
#include "libkernl.h"
#include "eekernel.h"

void
iSyncDCache(void *start, void *end)
{
	(void)start;
	(void)end;
#ifndef FREESCE_SKY_STUBS
	iFlushCache(0);
#endif
}
