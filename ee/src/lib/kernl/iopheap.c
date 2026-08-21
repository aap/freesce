/* iopheap.c -- 2.0 IOP heap manager front end (libkernl member
 * iopheap.o).  Replaces 1.0's shape (this member is a genuine
 * rebuild, not a recompile -- see LIBKERNL-PLAN.md's member diff).
 *
 * Same four entry points, same SIF client/RPC layout and fnos
 * (1=Alloc, 2=Free, 3=Load) as 1.0, but three real behaviour changes:
 *
 *  1. All four `printf` debug lines ("iop heapinit", "bind errr",
 *     "iop heap init exit", "name %s nsize %d\n") are gone -- 2.0's
 *     object has no relocation to `printf` at all, and correspondingly
 *     no .rodata section (1.0's held only those format strings).
 *  2. sceSifInitIopHeap now returns int (0 success, -1 if the bind
 *     RPC call itself fails outright) instead of 1.0's void, and no
 *     longer hangs forever on that failure -- 1.0's `printf("bind
 *     errr"); for(;;);` is simply gone.  The `cd.server == 0` retry
 *     spin is unchanged.  Also: 1.0 short-circuits a repeat call via
 *     `if (_bind >= 0) goto l_exit`; 2.0 has no such fast path and
 *     unconditionally re-attempts the bind on every call (read
 *     directly off the object: execution always falls straight
 *     through to the bind attempt, never tests `_bind` on entry).
 *  3. sceSifAllocIopHeap already guarded on `_bind < 0` at 1.0;
 *     sceSifFreeIopHeap and sceSifLoadIopHeap did not, and now do too
 *     (return 0 immediately if never successfully bound).
 *
 * sceSifLoadIopHeap's path-copy cap dropped from 1.0's 256 to 252
 * (truncation sentinel 255 -> 251) to keep the 256-byte dest+path
 * request buffer -- 2.0's _lih_data is 256B (4+252) where 1.0's was
 * 260B (4+256); confirmed from .bss layout, not guessed.  _fih_data
 * additionally gained `aligned(64)` in 2.0 (1.0 packs it right after
 * _aih_data with no gap; 2.0 leaves a 48-byte gap = a reserved 64-byte
 * slot, same pattern rdata/_aih_data already had at 1.0).
 *
 * Reversed from DTL-S12010 libkernl.a(iopheap.o); built with
 * 2.9-ee-990721 (make kernl-check).
 */
#include "devtab.h"

struct SifClient {		/* 1.0 sceSifClientData: 40 bytes, server @36 */
	u_int sdat[2];
	u_int rdat[2];
	void *buff;
	void *cbuf;
	u_int pad0;
	u_int pad1;
	u_int pad2;
	void *server;
};

extern int sceSifBindRpc(struct SifClient *, int, int);
extern int sceSifCallRpc(struct SifClient *, int, int, void *, int,
                         void *, int, void *, void *);

static int _bind = -1;
static struct SifClient cd;
static u_int rdata[4] __attribute__((aligned(64)));	/* 16B RPC response */
static u_int _aih_data[4] __attribute__((aligned(64)));	/* alloc request: [0] = size */
static u_int _fih_data[4] __attribute__((aligned(64)));	/* free request: [0] = pointer */
static u_char _lih_data[256] __attribute__((aligned(64)));	/* load request: [0..3]=dest [4..255]=path */

int sceSifInitIopHeap(void)
{
	int r, i;

	goto l_bind;
l_delay:
	i = 0x100000;
	do {
		i--;
	} while (i != -1);
l_bind:
	r = sceSifBindRpc(&cd, 0x80000003, 0);
	if (r < 0)
		return -1;
	if (cd.server == 0)
		goto l_delay;
	_bind = 0;
	return 0;
}

int sceSifAllocIopHeap(u_int size)
{
	int r;

	if (_bind < 0)
		return 0;
	_aih_data[0] = size;
	r = sceSifCallRpc(&cd, 1, 0, _aih_data, 4, rdata, 4, 0, 0);
	if (r < 0)
		return 0;
	return rdata[0];
}

int sceSifFreeIopHeap(void *ptr)
{
	int r;

	if (_bind < 0)
		return 0;
	_fih_data[0] = (u_int)ptr;
	r = sceSifCallRpc(&cd, 2, 0, _fih_data, 4, rdata, 4, 0, 0);
	if (r < 0)
		return -1;
	return rdata[0];
}

int sceSifLoadIopHeap(const u_char *path, void *dest)
{
	int r, i;
	u_char c;

	if (_bind < 0)
		return 0;
	i = 0;
	c = path[0];
	if (c != 0) {
		_lih_data[4] = c;
		do {
			i++;
			if (i >= 252)
				break;
			c = path[i];
			_lih_data[4 + i] = c;
		} while (c != 0);
	}
	if (i == 252) {
		i = 251;
		_lih_data[255] = 0;
	}
	*(u_int *)_lih_data = (u_int)dest;
	_lih_data[255] = 0;
	r = sceSifCallRpc(&cd, 3, 0, _lih_data, i + 5, rdata, 4, 0, 0);
	if (r < 0)
		return -1;
	return rdata[0];
}
