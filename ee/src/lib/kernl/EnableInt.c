/* _freesce_EnableInt: called by crt0 just before main().
 *
 * On SKY this must be a no-op: sky-device.c schedules interrupt_event
 * from device init and it retries every cycle until Status.IE is set,
 * so `ei` always raises one spurious interrupt.  That exception lands
 * in the fake monitor ROM (0xbfc00180, filled with reserved-instruction
 * vectors), which does sim_monitor(TODO) and restarts at stale $31,
 * re-running chunks of the program (observed: main() executed twice). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

void _freesce_EnableInt(void)
{
}

#else

void _freesce_EnableInt(void)
{
	__asm__ volatile("ei" ::: "memory");
}

#endif
