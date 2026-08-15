/*
 * cdvd036.c -- sceCdMmode/sceCdChgSys, as cdvd036.o in the original
 * libcdvd.a.
 *
 * The Mmode RPC's func number and byte counts live in data: the IOP side
 * can adjust the protocol, sceCdChgSys is a stub ("Illegal_function_call").
 */

#include "libcdvd_i.h"

static uint32_t rpc_mmode = 34;
static uint32_t outcnt_mmode = 4;
static uint32_t incnt_mmode = 4;

int
sceCdMmode(int media)
{
	int r;

	if (_sceCd_scmd_prechk(34) == 0)
		return 0;
	*(uint32_t *)_sceCd_scmdsdata = media;
	sceSifWriteBackDCache(_sceCd_scmdsdata, 4);
	if (sceSifCallRpc(&_sceCd_cd_scmd, rpc_mmode, 0,
	    _sceCd_scmdsdata, outcnt_mmode, _sceCd_scmdrdata,
	    incnt_mmode, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return 0;
	}
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}

int
sceCdChgSys(void)
{
	scePrintf("sceCdChgSys: Illegal_function_call\n");
	return 2;
}
