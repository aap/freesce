/*
 * cdvd047.c -- sceCdStInit/Start/SeekF/Seek/Stop/Read/Pause/Resume/Stat
 * and the internal sceCdStream, as cdvd047.o in the original libcdvd.a.
 *
 * The St* family is a thin layer over the stream n-command (wire func
 * number 9, internal prechk 15): each call packs {a0, a1, a2, command}
 * plus three parameter bytes (a start takes them from the caller's
 * sceCdRMode, everything else uses the never-written dum_mode) into
 * _sceCd_ncmdsdata and issues a blocking RPC.
 *
 * sceCdStRead loops in 2048-byte-sector chunks while the stream keeps
 * making progress, and reports the stream error word in *err.
 */

#include "libcdvd_i.h"

static uint32_t stm_status = 0;	/* 0 = stopped, 1 = streaming */
static uint8_t dum_mode[4];	/* parameter bytes, never written */

int
sceCdStInit(uint32_t bufmax, uint32_t bankmax, uint32_t iop_bufaddr)
{
	stm_status = 0;
	return sceCdStream(bufmax, bankmax, iop_bufaddr, 5, dum_mode);
}

int
sceCdStStart(uint32_t lbn, sceCdRMode *mode)
{
	stm_status = 1;
	return sceCdStream(lbn, 0, 0, 1, (uint8_t *)mode);
}

int
sceCdStSeekF(uint32_t lbn)
{
	return sceCdStream(lbn, 0, 0, 9, dum_mode);
}

int
sceCdStSeek(uint32_t lbn)
{
	return sceCdStream(lbn, 0, 0, 4, dum_mode);
}

int
sceCdStStop(void)
{
	stm_status = 0;
	return sceCdStream(0, 0, 0, 3, dum_mode);
}

int
sceCdStRead(uint32_t size, uint32_t *buf, uint32_t mode, uint32_t *err)
{
	uint32_t r, rlo, rhi;
	uint32_t n = 0, rc = 0;

	if (SCE_CD_debug > 0)
		scePrintf("sceCdStRead call read size= %d mode= %d\n", size, mode);
	if (stm_status == 0)
		return 0;
	sceSifWriteBackDCache(buf, size * 2048);
	if (mode == 0) {
		r = sceCdStream(0, size, (uint32_t)buf, 2, dum_mode);
		*err = r >> 16;
		return r & 0xffff;
	}
	for (;;) {
		r = sceCdStream(0, size - n, (uint32_t)((uint8_t *)buf + n * 2048),
		    2, dum_mode);
		rlo = r & 0xffff;
		rhi = r >> 16;
		if (rhi != 0) {
			rc = rhi;
			if (SCE_CD_debug > 0)
				scePrintf("sceCdStRead BLK Read cur_size= %d read_size= %d"
				    " req_size= %d err 0x%x\n", n, rlo, size, rhi);
		} else if (rlo == 0) {
			sceCdDelayThread(600);
		}
		n += rlo;
		if (n == size)
			break;
		if (rhi != 0 && rlo == 0)
			break;
	}
	if (SCE_CD_debug > 0)
		scePrintf("sceCdStRead BLK Read Ended\n");
	*err = rc;
	return n;
}

int
sceCdStPause(void)
{
	stm_status = 0;
	if (SCE_CD_debug > 0)
		scePrintf("sceCdStPause call\n");
	return sceCdStream(0, 0, 0, 7, dum_mode);
}

int
sceCdStResume(void)
{
	stm_status = 1;
	if (SCE_CD_debug > 0)
		scePrintf("sceCdStResume call\n");
	return sceCdStream(0, 0, 0, 8, dum_mode);
}

int
sceCdStStat(void)
{
	if (SCE_CD_debug > 0)
		scePrintf("sceCdStStat call\n");
	return sceCdStream(0, 0, 0, 6, dum_mode);
}

int
sceCdStream(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3,
    uint8_t *param)
{
	uint32_t *p = (uint32_t *)_sceCd_ncmdsdata;
	int r;

	if (_sceCd_ncmd_prechk(15) == 0)
		return 0;
	if (SCE_CD_debug > 0)
		scePrintf("call cdreadstm call\n");
	p[0] = a0;
	p[1] = a1;
	p[2] = a2;
	p[3] = a3;
	if (param != NULL) {
		_sceCd_ncmdsdata[16] = param[0];
		_sceCd_ncmdsdata[17] = param[1];
		_sceCd_ncmdsdata[18] = param[2];
	}
	if (SCE_CD_debug > 0)
		scePrintf("call cdreadstm cmd\n");
	sceSifWriteBackDCache(_sceCd_ncmdsdata, 20);
	if (sceSifCallRpc(&_sceCd_cd_ncmd, 9, 0, _sceCd_ncmdsdata, 20,
	    _sceCd_ncmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	if (SCE_CD_debug > 0)
		scePrintf("cdread end\n");
	r = *(int *)(0x20000000 | (uintptr_t)_sceCd_ncmdrdata);
	SignalSema(_sceCd_ncmd_semid);
	return r;
}
