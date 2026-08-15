/*
 * cdvd015.c -- sceCdGetError, as cdvd015.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

int
sceCdGetError(void)
{
	int r;

	if (_sceCd_scmd_prechk(3) == 0)
		return -1;
	if (sceSifCallRpc(&_sceCd_cd_scmd, 4, 0, 0, 0,
	    _sceCd_scmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return -1;
	}
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}
