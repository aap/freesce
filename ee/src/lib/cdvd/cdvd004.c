/*
 * cdvd004.c -- sceCdReadChain, as cdvd004.o in the original libcdvd.a.
 *
 * The chain is a flat word array {lbn, sectors, buffer, ...} terminated by
 * 0xffffffff (up to 192 words).  It is copied into _sceCd_ncmdsdata with
 * three -1 words at the last complete entry, the read mode packed at
 * +780 and the read-position address at +784; the whole 788 bytes go out
 * as one n-command.
 */

#include "libcdvd_i.h"

int
sceCdReadChain(uint32_t *read_tag, sceCdRMode *mode)
{
	uint32_t sector_size;
	uint32_t nwords = 0;
	uint32_t nentries;
	uint32_t addr;
	int i;

	if ((_sceCd_ee_read_mode & SCECdNoCheckReady) == 0) {
		if (sceCdNcmdDiskReady() == SCECdNotReady)
			return 0;
	}
	if (_sceCd_ncmd_prechk(3) == 0)
		return 0;
	if (SCE_CD_debug > 0)
		scePrintf("call CdReadChain cmd 0\n");
	if (read_tag[0] != 0xffffffff) {
		uint32_t w = read_tag[0];

		for (;;) {
			*(uint32_t *)(_sceCd_ncmdsdata + nwords * 4) = w;
			nwords++;
			if (nwords >= 192)
				break;
			w = read_tag[nwords];
			if (w == 0xffffffff)
				break;
		}
	}
	nentries = nwords / 3;
	*(uint32_t *)(_sceCd_ncmdsdata + nentries * 12) = 0xffffffff;
	*(uint32_t *)(_sceCd_ncmdsdata + nentries * 12 + 4) = 0xffffffff;
	*(uint32_t *)(_sceCd_ncmdsdata + nentries * 12 + 8) = 0xffffffff;
	_sceCd_ncmdsdata[780] = mode->trycount;
	_sceCd_ncmdsdata[781] = mode->spindlctrl;
	_sceCd_ncmdsdata[782] = mode->datapattern;
	*(uint32_t *)(_sceCd_ncmdsdata + 784) = (uint32_t)&_sceCd_Read_cur_pos;
	if (mode->datapattern == SCECdSecS2328)
		sector_size = 2328;
	else if (mode->datapattern == SCECdSecS2340)
		sector_size = 2340;
	else
		sector_size = 2048;
	if (SCE_CD_debug > 0)
		scePrintf("call CdReadChain cmd 1\n");
	_sceCd_Read_cur_pos = 0;
	for (i = 1; i < nentries * 3; i += 3) {
		if ((_sceCd_ee_read_mode & SCECdNoWriteBackDCache) != 0)
			break;
		addr = *(uint32_t *)(_sceCd_ncmdsdata + (i + 1) * 4);
		if ((addr & 1) == 0) {
			if (SCE_CD_debug > 0)
				scePrintf("sceSifWriteBackDCache addr= 0x%08x size= %d\n",
				    addr, *(uint32_t *)(_sceCd_ncmdsdata + i * 4) *
				    sector_size);
			sceSifWriteBackDCache((void *)addr,
			    *(uint32_t *)(_sceCd_ncmdsdata + i * 4) * sector_size);
		}
		if ((_sceCd_ee_read_mode & SCECdNoWriteBackDCache) != 0)
			break;
	}
	sceSifWriteBackDCache(_sceCd_ncmdsdata, 24);
	sceSifWriteBackDCache(&_sceCd_Read_cur_pos, 4);
	if (SCE_CD_debug > 0)
		scePrintf("call CdReadChain cmd 2\n");
	sceCdCbfunc_num = SCECdFuncRead;
	_sceCd_c_cb_sem = 1;
	if (sceSifCallRpc(&_sceCd_cd_ncmd, 15, SIF_RPCM_NOWAIT,
	    _sceCd_ncmdsdata, 788, 0, 0, _sceCd_cd_callback,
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
