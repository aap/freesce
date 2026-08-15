/*
 * cdvd010.c -- sceCdSeek, as cdvd010.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

int
sceCdSeek(uint32_t lbn)
{
	if (sceCdNcmdDiskReady() == SCECdNotReady)
		return 0;
	if (_sceCd_ncmd_prechk(9) == 0)
		return 0;
	_sceCd_ncmdsdata[0] = lbn;
	sceSifWriteBackDCache(_sceCd_ncmdsdata, 4);
	sceCdCbfunc_num = SCECdFuncSeek;
	_sceCd_c_cb_sem = 1;
	if (sceSifCallRpc(&_sceCd_cd_ncmd, 5, SIF_RPCM_NOWAIT,
	    _sceCd_ncmdsdata, 4, 0, 0, _sceCd_cd_callback,
	    &sceCdCbfunc_num) < 0) {
		sceCdCbfunc_num = 0;
		_sceCd_c_cb_sem = 0;
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	return 1;
}
