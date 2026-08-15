/*
 * cdvd005.c -- sceCdRead, as cdvd005.o in the original libcdvd.a.
 *
 * The read request fills the first six words of _sceCd_ncmdsdata: lbn,
 * sectors, buffer, the packed read mode, the intr-data record address and
 * the read-position address.  The RPC end function is _sceCd_cd_read_intr,
 * which fixes up unaligned reads and records the completion.
 */

#include "libcdvd_i.h"

int
sceCdRead(uint32_t lbn, uint32_t sectors, void *buf, sceCdRMode *mode)
{
	uint32_t bufSize;

	if ((_sceCd_ee_read_mode & SCECdNoCheckReady) == 0) {
		if (sceCdNcmdDiskReady() == SCECdNotReady)
			return 0;
	}
	if (_sceCd_ncmd_prechk(4) == 0)
		return 0;
	*(uint32_t *)_sceCd_ncmdsdata = lbn;
	*(uint32_t *)(_sceCd_ncmdsdata + 4) = sectors;
	*(uint32_t *)(_sceCd_ncmdsdata + 8) = (uint32_t)buf;
	_sceCd_ncmdsdata[12] = mode->trycount;
	_sceCd_ncmdsdata[13] = mode->spindlctrl;
	_sceCd_ncmdsdata[14] = mode->datapattern;
	*(uint32_t *)(_sceCd_ncmdsdata + 16) = (uint32_t)_sceCd_rd_intr_data;
	*(uint32_t *)(_sceCd_ncmdsdata + 20) = (uint32_t)&_sceCd_Read_cur_pos;
	if (mode->datapattern == SCECdSecS2328)
		bufSize = sectors * 2328;
	else if (mode->datapattern == SCECdSecS2340)
		bufSize = sectors * 2340;
	else
		bufSize = sectors * 2048;
	_sceCd_Read_cur_pos = 0;
	if ((_sceCd_ee_read_mode & SCECdNoWriteBackDCache) == 0)
		sceSifWriteBackDCache(buf, bufSize);
	sceSifWriteBackDCache(_sceCd_rd_intr_data, 144);
	sceSifWriteBackDCache(_sceCd_ncmdsdata, 24);
	sceSifWriteBackDCache(&_sceCd_Read_cur_pos, 4);
	if (SCE_CD_debug > 0)
		scePrintf("call cdread cmd\n");
	sceCdCbfunc_num = SCECdFuncRead;
	_sceCd_c_cb_sem = 1;
	if (sceSifCallRpc(&_sceCd_cd_ncmd, 1, SIF_RPCM_NOWAIT,
	    _sceCd_ncmdsdata, 24, 0, 0, _sceCd_cd_read_intr,
	    _sceCd_rd_intr_data) < 0) {
		sceCdCbfunc_num = 0;
		_sceCd_c_cb_sem = 0;
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	if (SCE_CD_debug > 0)
		scePrintf("cdread end\n");
	return 1;
}
