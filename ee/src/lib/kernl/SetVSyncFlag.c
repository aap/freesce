/* SetVSyncFlag: ask the kernel to set *flag0 at the next vblank start and
 * *flag1 at vblank end (syscall 115).  VSync2 uses it to escape its poll
 * loop when the field it wanted has already gone by. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
SetVSyncFlag(int *flag0, int *flag1)
{
	/* Nothing raises vblank in the simulator, so report it immediately
	 * rather than leave VSync2 waiting on a flag that never sets. */
	if(flag0)
		*flag0 = 1;
	if(flag1)
		*flag1 = 1;
	return 0;
}

#else

int
SetVSyncFlag(int *flag0, int *flag1)
{
	return _fs_sc2(115, (int)flag0, (int)flag1);
}

#endif
