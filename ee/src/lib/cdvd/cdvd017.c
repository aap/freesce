/*
 * cdvd017.c -- sceCdStatus, as cdvd017.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

int
sceCdStatus(void)
{
	int r;

	if (_sceCd_scmd_prechk(2) == 0)
		return -1;
	if (sceSifCallRpc(&_sceCd_cd_scmd, 12, 0, 0, 0,
	    _sceCd_scmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return -1;
	}
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	if (SCE_CD_debug >= 2)
		scePrintf("status called\n");
	return r;
}
