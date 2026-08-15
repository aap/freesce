/*
 * cdvd035.c -- sceCdPowerOff, as cdvd035.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

int
sceCdPowerOff(int *stat)
{
	int r;

	if (_sceCd_scmd_prechk(33) == 0)
		return 0;
	if (sceSifCallRpc(&_sceCd_cd_scmd, 33, 0, 0, 0,
	    _sceCd_scmdrdata, 8, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return 0;
	}
	*stat = *(volatile int *)
	    (0x20000000 | (uintptr_t)&_sceCd_scmdrdata[4]);
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}
