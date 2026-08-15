/*
 * cdvd018.c -- sceCdBreak, as cdvd018.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

int
sceCdBreak(void)
{
	int r;

	if (_sceCd_scmd_prechk(30) == 0)
		return 0;
	sceCdCbfunc_num = SCECdFuncBreak;
	if (sceSifCallRpc(&_sceCd_cd_scmd, 22, 0, 0, 0,
	    _sceCd_scmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		sceCdCbfunc_num = 0;
		return 0;
	}
	sceCdCbfunc_num = 0;
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}
