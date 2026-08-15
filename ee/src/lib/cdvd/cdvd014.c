/*
 * cdvd014.c -- sceCdGetDiskType/sceCdGetDiskType2, as cdvd014.o.
 */

#include "libcdvd_i.h"

int
sceCdGetDiskType2(void)
{
	int r;

	if (_sceCd_scmd_prechk(1) == 0)
		return -1;
	if (sceSifCallRpc(&_sceCd_cd_scmd, 3, 0, 0, 0,
	    _sceCd_scmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return -1;
	}
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}

int
sceCdGetDiskType(void)
{
	int r = sceCdGetDiskType2();

	if (~r == 0)
		return 0;
	return r;
}
