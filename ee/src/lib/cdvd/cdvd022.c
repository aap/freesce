/*
 * cdvd022.c -- _sceCdRM, as cdvd022.o in the original libcdvd.a.
 *
 * The 24-byte reply is {status, word, 16-byte block}; the word goes to
 * *a1 and the block to a0.
 */

#include "libcdvd_i.h"

int
_sceCdRM(int a0, void *a1)
{
	int r;

	if (_sceCd_scmd_prechk(5) == 0)
		return 0;
	if (sceSifCallRpc(&_sceCd_cd_scmd, 26, 0, 0, 0,
	    _sceCd_scmdrdata, 24, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return 0;
	}
	memcpy((void *)a0,
	    (void *)(0x20000000 | (uintptr_t)&_sceCd_scmdrdata[8]), 16);
	*(uint32_t *)a1 = *(volatile uint32_t *)
	    (0x20000000 | (uintptr_t)&_sceCd_scmdrdata[4]);
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}
