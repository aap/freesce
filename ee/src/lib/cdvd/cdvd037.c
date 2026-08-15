/*
 * cdvd037.c -- sceCdCtrlADout, as cdvd037.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

int
sceCdCtrlADout(int param, int *stat)
{
	int r;

	if (_sceCd_scmd_prechk(13) == 0)
		return 0;
	*(uint32_t *)_sceCd_scmdsdata = param;
	sceSifWriteBackDCache(_sceCd_scmdsdata, 4);
	if (sceSifCallRpc(&_sceCd_cd_scmd, 21, 0,
	    _sceCd_scmdsdata, 4, _sceCd_scmdrdata, 8, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return 0;
	}
	*stat = *(volatile int *)
	    (0x20000000 | (uintptr_t)&_sceCd_scmdrdata[4]);
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}
