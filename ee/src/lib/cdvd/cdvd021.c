/*
 * cdvd021.c -- _sceCdSetTimeout/sceCdReadDvdDualInfo, as cdvd021.o in the
 * original libcdvd.a.
 */

#include "libcdvd_i.h"

int
_sceCdSetTimeout(int a0, int a1)
{
	int r;

	if (_sceCd_scmd_prechk(37) == 0)
		return 0;
	*(uint32_t *)_sceCd_scmdsdata = a0;
	*(uint32_t *)(_sceCd_scmdsdata + 4) = a1;
	sceSifWriteBackDCache(_sceCd_scmdsdata, 8);
	if (sceSifCallRpc(&_sceCd_cd_scmd, 37, 0,
	    _sceCd_scmdsdata, 8, _sceCd_scmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return 0;
	}
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}

int
sceCdReadDvdDualInfo(int *on_dual, uint32_t *layer1_start)
{
	int r;

	if (_sceCd_scmd_prechk(39) == 0)
		return 0;
	if (sceSifCallRpc(&_sceCd_cd_scmd, 39, 0, 0, 0,
	    _sceCd_scmdrdata, 12, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return 0;
	}
	*on_dual = *(volatile int *)
	    (0x20000000 | (uintptr_t)&_sceCd_scmdrdata[4]);
	*layer1_start = *(volatile uint32_t *)
	    (0x20000000 | (uintptr_t)&_sceCd_scmdrdata[8]);
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}
