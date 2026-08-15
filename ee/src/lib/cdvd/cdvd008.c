/*
 * cdvd008.c -- sceCdReadCDDA/sceCdReadCDDA0, as cdvd008.o in the original
 * libcdvd.a.
 *
 * ReadCDDA0 takes a fifth flag selecting the stream flavour of the RPC:
 * nonzero uses func number 16 with callback number 12 (the CddaSt*
 * family's numbers); zero is the plain CDDA read (fno 2, SCECdFuncReadCDDA).
 */

#include "libcdvd_i.h"

int
sceCdReadCDDA0(uint32_t lbn, uint32_t sectors, void *buf, sceCdRMode *mode,
    int nocb)
{
	uint32_t bufSize;

	if ((_sceCd_ee_read_mode & SCECdNoCheckReady) == 0) {
		if (sceCdNcmdDiskReady() == SCECdNotReady)
			return 0;
	}
	if (_sceCd_ncmd_prechk(7) == 0)
		return 0;
	*(uint32_t *)_sceCd_ncmdsdata = lbn;
	*(uint32_t *)(_sceCd_ncmdsdata + 4) = sectors;
	*(uint32_t *)(_sceCd_ncmdsdata + 8) = (uint32_t)buf;
	_sceCd_ncmdsdata[12] = mode->trycount;
	_sceCd_ncmdsdata[13] = mode->spindlctrl;
	_sceCd_ncmdsdata[14] = mode->datapattern;
	*(uint32_t *)(_sceCd_ncmdsdata + 16) = (uint32_t)_sceCd_rd_intr_data;
	if (mode->datapattern == 1)
		bufSize = sectors * 2368;
	else if (mode->datapattern == 2)
		bufSize = sectors * 2448;
	else
		bufSize = sectors * 2352;
	if ((_sceCd_ee_read_mode & SCECdNoWriteBackDCache) == 0)
		sceSifWriteBackDCache(buf, bufSize);
	sceSifWriteBackDCache(_sceCd_rd_intr_data, 144);
	sceSifWriteBackDCache(_sceCd_ncmdsdata, 24);
	_sceCd_c_cb_sem = 1;
	if (nocb == 0) {
		sceCdCbfunc_num = SCECdFuncReadCDDA;
		if (sceSifCallRpc(&_sceCd_cd_ncmd, 2, SIF_RPCM_NOWAIT,
		    _sceCd_ncmdsdata, 24, 0, 0, _sceCd_cd_read_intr,
		    _sceCd_rd_intr_data) < 0) {
			sceCdCbfunc_num = 0;
			_sceCd_c_cb_sem = 0;
			SignalSema(_sceCd_ncmd_semid);
			return 0;
		}
	} else {
		sceCdCbfunc_num = SCECdFuncCddaStream;
		if (sceSifCallRpc(&_sceCd_cd_ncmd, 16, SIF_RPCM_NOWAIT,
		    _sceCd_ncmdsdata, 24, 0, 0, _sceCd_cd_read_intr,
		    _sceCd_rd_intr_data) < 0) {
			sceCdCbfunc_num = 0;
			_sceCd_c_cb_sem = 0;
			SignalSema(_sceCd_ncmd_semid);
			return 0;
		}
	}
	if (SCE_CD_debug > 0)
		scePrintf("cdda read end\n");
	return 1;
}

int
sceCdReadCDDA(uint32_t lbn, uint32_t sectors, void *buf, sceCdRMode *mode)
{
	return sceCdReadCDDA0(lbn, sectors, buf, mode, 0);
}
