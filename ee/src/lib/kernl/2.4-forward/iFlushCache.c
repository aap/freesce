/* iFlushCache: instruction-cache flush. */
#include "eekernel.h"

void iFlushCache(int mode)
{
#ifdef FREESCE_SKY_STUBS
	(void)mode;
#else
	FlushCache(mode);
#endif
}
