/*
 * cdvd048.c -- sceCddaStInit/Start/SeekF/Seek/Stop/Read/Pause/Resume/Stat
 * and the internal sceCddaStream, as cdvd048.o in the original libcdvd.a.
 *
 * Same skeleton as cdvd047.c (stream func number 10) with the CDDA sector
 * size (2352/2368/2448 selected by sceCddaStInit's datapattern argument,
 * kept in dasector_size) and no Pause/Resume/Stat debug prints.
 */

#include "libcdvd_i.h"

static uint32_t dasector_size = 2352;	/* per the datapattern */
static uint32_t dastm_status = 0;	/* 0 = stopped, 1 = streaming */
static uint8_t dadum_mode[4];		/* [2] = datapattern, else 0 */

int
sceCddaStInit(uint32_t bufmax, uint32_t bankmax, uint32_t iop_bufaddr,
    int datapattern)
{
	dastm_status = 0;
	dadum_mode[2] = datapattern;
	if (datapattern == 1)
		dasector_size = 2368;
	else if (datapattern < 2)
		dasector_size = 2352;
	else if (datapattern == 2)
		dasector_size = 2448;
	else
		dasector_size = 2352;
	return sceCddaStream(bufmax, bankmax, iop_bufaddr, 5, dadum_mode);
}

int
sceCddaStStart(uint32_t lbn, sceCdRMode *mode)
{
	dastm_status = 1;
	return sceCddaStream(lbn, 0, 0, 1, (uint8_t *)mode);
}

int
sceCddaStSeekF(uint32_t lbn)
{
	return sceCddaStream(lbn, 0, 0, 9, dadum_mode);
}

int
sceCddaStSeek(uint32_t lbn)
{
	return sceCddaStream(lbn, 0, 0, 4, dadum_mode);
}

int
sceCddaStStop(void)
{
	dastm_status = 0;
	return sceCddaStream(0, 0, 0, 3, dadum_mode);
}

int
sceCddaStRead(uint32_t size, uint32_t *buf, uint32_t mode, uint32_t *err)
{
	uint32_t r, rlo, rhi;
	uint32_t n = 0, rc = 0;

	if (SCE_CD_debug > 0)
		scePrintf("sceCddaStRead call read size= %d mode= %d\n", size, mode);
	if (dastm_status == 0)
		return 0;
	sceSifWriteBackDCache(buf, size * dasector_size);
	if (mode == 0) {
		/* the object falls through to the end print and *err with
		 * the single reply's rlo/rhi (unlike cdvd047's early return) */
		r = sceCddaStream(0, size, (uint32_t)buf, 2, dadum_mode);
		n = r & 0xffff;
		rc = r >> 16;
	} else {
		for (;;) {
			r = sceCddaStream(0, size - n,
			    (uint32_t)((uint8_t *)buf + n * dasector_size), 2,
			    dadum_mode);
			rlo = r & 0xffff;
			rhi = r >> 16;
			if (rhi != 0) {
				rc = rhi;
				if (SCE_CD_debug > 0)
					scePrintf("sceCddaStRead BLK Read cur_size= %d"
					    " read_size= %d req_size= %d err 0x%x\n",
					    n, rlo, size, rhi);
			} else if (rlo == 0) {
				sceCdDelayThread(600);
			}
			n += rlo;
			if (n == size)
				break;
			if (rhi != 0 && rlo == 0)
				break;
		}
	}
	if (SCE_CD_debug > 0)
		scePrintf("sceCddaStRead Read Ended Read:%d err:%02x\n", n, rc);
	*err = rc;
	return n;
}

int
sceCddaStPause(void)
{
	dastm_status = 0;
	return sceCddaStream(0, 0, 0, 7, dadum_mode);
}

int
sceCddaStResume(void)
{
	dastm_status = 1;
	return sceCddaStream(0, 0, 0, 8, dadum_mode);
}

int
sceCddaStStat(void)
{
	return sceCddaStream(0, 0, 0, 6, dadum_mode);
}

int
sceCddaStream(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3,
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
	if (sceSifCallRpc(&_sceCd_cd_ncmd, 10, 0, _sceCd_ncmdsdata, 20,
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
