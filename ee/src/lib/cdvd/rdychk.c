/*
 * rdychk.c -- sceCdDriveCheckForErxLoading, as rdychk.o in the original
 * libcdvd.a.
 *
 * Self-contained probe used by the ERX loader before libcdvd is up: it
 * initialises its own SIF client, binds private n- and s-command servers
 * (0x80000595 / 0x80000593) with busy-wait retry, asks the drive if it is
 * ready (n-command 14) and what disk type is present (s-command 3), and
 * reports the raw replies through the two output words.  No dependency on
 * the cdvd000.c state machine.
 */

#include <libcdvd.h>
#include <sifrpc.h>

#ifdef __ee__
#include <sifcmd.h>
#else
#define _EE 1
#include <tamtypes.h>
#include <sifcmd.h>
#include <stdio.h>
#define scePrintf printf
#endif

typedef sceSifClientData cd_sifclient;

/* gcc 2.9 predates noinline (the attribute is ignored with a warning);
 * it would not inline these functions anyway -- the attribute exists
 * for gcc 15, which collapses them otherwise. */
#if defined(__GNUC__) && __GNUC__ >= 3
#define NOINLINE __attribute__((noinline))
#else
#define NOINLINE
#endif

static int SCE_CD_debug;			/* 0x00 */
static uint32_t _sceCd_rdata;			/* recv word */
static cd_sifclient _sceCd_cd_ncmd;
static cd_sifclient _sceCd_cd_scmd;

static int _ncmd_bind = -1;
static int _scmd_bind = -1;

/* The original keeps these as separate local functions (the 2.x compiler
 * did not inline them); noinline preserves that shape under gcc 15.
 */
static int
_sceCd_ncmd_init(void) NOINLINE;

static int
_sceCd_ncmd_init(void)
{
	int r;

	if (_ncmd_bind >= 0)
		return 1;
	for (;;) {
		r = sceSifBindRpc(&_sceCd_cd_ncmd, 0x80000595, 0);
		if (r >= 0 && _sceCd_cd_ncmd.serve != 0) {
			_ncmd_bind = 0;
			return 1;
		}
		if (r >= 0) {
			/* bind reported success but the server pointer is not
			 * filled in yet: spin and retry.  The original seeds
			 * the counter in the branch's delay slot, so this is
			 * the SAME 0x100000 loop as the error path below
			 * (rule 4b). */
			for (r = 0x100000; r != -1; r--)
				;
			continue;
		}
		if (SCE_CD_debug > 0)
			scePrintf("Libcdvd bind err N CMD\n");
		for (r = 0x100000; r != -1; r--)
			;
	}
}

static int
_sceCd_scmd_init(void) NOINLINE;

static int
_sceCd_scmd_init(void)
{
	int r;

	if (_scmd_bind >= 0)
		return 1;
	for (;;) {
		r = sceSifBindRpc(&_sceCd_cd_scmd, 0x80000593, 0);
		if (r >= 0 && _sceCd_cd_scmd.serve != 0) {
			_scmd_bind = 0;
			return 1;
		}
		if (r >= 0) {
			/* same spin as the N-command path: 0x100000, seeded in
			 * the branch delay slot in the original (rule 4b) */
			for (r = 0x100000; r != -1; r--)
				;
			continue;
		}
		if (SCE_CD_debug > 0)
			scePrintf("Libcdvd bind err S cmd\n");
		for (r = 0x100000; r != -1; r--)
			;
	}
}

static int
_sceCdNcmdDiskReady(int *p) NOINLINE;

static int
_sceCdNcmdDiskReady(int *p)
{
	int r;

	r = sceSifCallRpc(&_sceCd_cd_ncmd, 14, 0, 0, 0, &_sceCd_rdata, 4, 0, 0);
	if (r < 0)
		return 0;
	*p = *(volatile uint32_t *)(0x20000000 | (uintptr_t)&_sceCd_rdata);
	return 1;
}

static int
_sceCdGetDiskType(int *p) NOINLINE;

static int
_sceCdGetDiskType(int *p)
{
	int r;

	r = sceSifCallRpc(&_sceCd_cd_scmd, 3, 0, 0, 0, &_sceCd_rdata, 4, 0, 0);
	if (r < 0)
		return 0;
	*p = *(volatile uint32_t *)(0x20000000 | (uintptr_t)&_sceCd_rdata);
	return 1;
}

int
sceCdDriveCheckForErxLoading(int *disk_ready, uint32_t *disk_type)
{
	sceSifInitRpc(0);
	_sceCd_ncmd_init();
	_sceCd_scmd_init();
	if (_sceCdNcmdDiskReady((int *)disk_ready) == 0)
		return 0;
	return _sceCdGetDiskType((int *)disk_type) != 0;
}
