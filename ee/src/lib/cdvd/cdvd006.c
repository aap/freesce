/*
 * cdvd006.c -- sceCdReadIOPm, as cdvd006.o in the original libcdvd.a.
 *
 * Reads into IOP memory: no EE-side buffer, so the end function is the
 * plain callback recorder, not the read fixup.
 */

#include "libcdvd_i.h"

int
sceCdReadIOPm(uint32_t lbn, uint32_t sectors, void *buf, sceCdRMode *mode)
{
	if ((_sceCd_ee_read_mode & SCECdNoCheckReady) == 0) {
		if (sceCdNcmdDiskReady() == SCECdNotReady)
			return 0;
	}
	if (_sceCd_ncmd_prechk(5) == 0)
		return 0;
	*(uint32_t *)_sceCd_ncmdsdata = lbn;
	*(uint32_t *)(_sceCd_ncmdsdata + 4) = sectors;
	*(uint32_t *)(_sceCd_ncmdsdata + 8) = (uint32_t)buf;
	_sceCd_ncmdsdata[12] = mode->trycount;
	_sceCd_ncmdsdata[13] = mode->spindlctrl;
	_sceCd_ncmdsdata[14] = mode->datapattern;
	*(uint32_t *)(_sceCd_ncmdsdata + 16) = (uint32_t)_sceCd_rd_intr_data;
	*(uint32_t *)(_sceCd_ncmdsdata + 20) = (uint32_t)&_sceCd_Read_cur_pos;
	sceSifWriteBackDCache(_sceCd_ncmdsdata, 24);
	sceCdCbfunc_num = SCECdFuncRead;
	_sceCd_c_cb_sem = 1;
	if (sceSifCallRpc(&_sceCd_cd_ncmd, 13, SIF_RPCM_NOWAIT,
	    _sceCd_ncmdsdata, 24, 0, 0, _sceCd_cd_callback,
	    &sceCdCbfunc_num) < 0) {
		sceCdCbfunc_num = 0;
		_sceCd_c_cb_sem = 0;
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	if (SCE_CD_debug > 0)
		scePrintf("cdread end\n");
	return 1;
}
