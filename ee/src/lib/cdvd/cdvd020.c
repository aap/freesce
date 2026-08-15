/*
 * cdvd020.c -- sceCdChangeThreadPriority, as cdvd020.o.
 */

#include "libcdvd_i.h"

int
sceCdChangeThreadPriority(int prio)
{
	int r;

	if (_sceCd_scmd_prechk(35) == 0)
		return -1;
	*(uint32_t *)_sceCd_scmdsdata = prio;
	sceSifWriteBackDCache(_sceCd_scmdsdata, 4);
	if (sceSifCallRpc(&_sceCd_cd_scmd, 35, 0,
	    _sceCd_scmdsdata, 4, _sceCd_scmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return -1;
	}
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}
