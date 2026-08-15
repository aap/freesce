/*
 * cdvd009.c -- sceCdGetToc, as cdvd009.o in the original libcdvd.a.
 *
 * The TOC is DMA'd into the internal 2064-byte buffer; the copy to the
 * caller is 1024 bytes when the reply's second word is set, otherwise
 * 2048 + 16.
 */

#include "libcdvd_i.h"

static uint8_t tocbf[2064];

int
sceCdGetToc(uint8_t *toc)
{
	uint8_t *src;
	int r;

	if (_sceCd_ncmd_prechk(8) == 0)
		return 0;
	*(uint32_t *)_sceCd_ncmdsdata = (uint32_t)tocbf;
	sceSifWriteBackDCache(tocbf, 2064);
	sceSifWriteBackDCache(_sceCd_ncmdsdata, 12);
	sceCdCbfunc_num = SCECdFuncGetToc;
	if (sceSifCallRpc(&_sceCd_cd_ncmd, 4, 0,
	    _sceCd_ncmdsdata, 12, _sceCd_ncmdrdata, 8, 0, 0) < 0) {
		sceCdCbfunc_num = 0;
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	sceCdCbfunc_num = 0;
	src = (uint8_t *)(0x20000000 | (uintptr_t)tocbf);
	if (_sceCd_ncmdrdata[4] != 0) {
		memcpy(toc, src, 2048);
		memcpy(toc + 2048, src + 2048, 16);
	} else {
		memcpy(toc, src, 1024);
	}
	/* the one place in the library that reads the reply cached */
	r = _sceCd_ncmdrdata[0];
	SignalSema(_sceCd_ncmd_semid);
	return r;
}
