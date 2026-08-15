/*
 * cdvd011.c -- sceCdStandby, as cdvd011.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

int
sceCdStandby(void)
{
	if (sceCdNcmdDiskReady() == SCECdNotReady)
		return 0;
	if (_sceCd_ncmd_prechk(10) == 0)
		return 0;
	sceCdCbfunc_num = SCECdFuncStandby;
	_sceCd_c_cb_sem = 1;
	if (sceSifCallRpc(&_sceCd_cd_ncmd, 6, SIF_RPCM_NOWAIT,
	    0, 0, 0, 0, _sceCd_cd_callback, &sceCdCbfunc_num) < 0) {
		sceCdCbfunc_num = 0;
		_sceCd_c_cb_sem = 0;
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	return 1;
}
