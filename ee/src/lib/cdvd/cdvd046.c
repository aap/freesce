/*
 * cdvd046.c -- sceCdTrayReq, as cdvd046.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

int
sceCdTrayReq(int param, uint32_t *traychk)
{
	int r;

	if (_sceCd_scmd_prechk(26) == 0)
		return -1;
	*(uint32_t *)_sceCd_scmdsdata = param;
	sceSifWriteBackDCache(_sceCd_scmdsdata, 4);
	if (sceSifCallRpc(&_sceCd_cd_scmd, 5, 0,
	    _sceCd_scmdsdata, 4, _sceCd_scmdrdata, 8, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return -1;
	}
	if (traychk != 0)
		*traychk = *(volatile uint32_t *)
		    (0x20000000 | (uintptr_t)&_sceCd_scmdrdata[4]);
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}
