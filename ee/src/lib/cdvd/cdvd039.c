/*
 * cdvd039.c -- sceCdReadClock, as cdvd039.o in the original libcdvd.a.
 *
 * The 16-byte reply is {result, clock[8]}; the clock bytes go to the
 * caller's sceCdCLOCK.
 */

#include "libcdvd_i.h"

int
sceCdReadClock(sceCdCLOCK *rtc)
{
	int r;

	if (_sceCd_scmd_prechk(15) == 0)
		return 0;
	if (sceSifCallRpc(&_sceCd_cd_scmd, 1, 0, 0, 0,
	    _sceCd_scmdrdata, 16, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return 0;
	}
	memcpy(rtc, (void *)(0x20000000 | (uintptr_t)&_sceCd_scmdrdata[4]), 8);
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}
