/* iopheap.c -- 1.0 IOP heap manager front end (libkernl member
 * iopheap.o).
 *
 * sceSifInitIopHeap binds the IOP heap server (0x80000003) once
 * (_bind flag, 0x100000 spin until the server answers);
 * sceSifAllocIopHeap/sceSifFreeIopHeap/sceSifLoadIopHeap send the
 * alloc/free/load RPCs (fnos 1/2/3) with 4-byte request/response
 * buffers; Load packs the path (256-char cap, NUL at +259) behind a
 * dest-address word and prints "name %s nsize %d\n".
 *
 * Reversed from DTL-S12000 libkernl.a(iopheap.o); built with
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

extern int printf(const char *, ...);
extern int sceSifBindRpc(struct SifClient *, int, int);
extern int sceSifCallRpc(struct SifClient *, int, int, void *, int,
                         void *, int, void *, void *);

static int _bind = -1;
static struct SifClient cd;
static u_int rdata[4] __attribute__((aligned(64)));	/* 16B RPC response */
static u_int _aih_data[4] __attribute__((aligned(64)));	/* alloc request: [0] = size */
static u_int _fih_data[4];	/* free request: [0] = pointer */
static u_char _lih_data[260];	/* load request: [0..3]=dest [4..259]=path */

void sceSifInitIopHeap(void)
{
	int r, i;

	printf("iop heapinit\n");
	if (_bind >= 0)
		goto l_exit;
	goto l_bind;
l_delay:
	i = 0x100000;
	do {
		i--;
	} while (i != -1);
l_bind:
	r = sceSifBindRpc(&cd, 0x80000003, 0);
	if (r < 0) {
		printf("bind errr\n");
		for (;;)
			;
	}
	if (cd.server == 0)
		goto l_delay;
	_bind = 0;
l_exit:
	printf("iop heap init exit \n");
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

	i = 0;
	c = path[0];
	if (c != 0) {
		_lih_data[4] = c;
		do {
			i++;
			if (i >= 256)
				break;
			c = path[i];
			_lih_data[4 + i] = c;
		} while (c != 0);
	}
	if (i == 256) {
		i = 255;
		_lih_data[259] = 0;
	}
	printf("name %s nsize %d\n", path, i);
	*(u_int *)_lih_data = (u_int)dest;
	_lih_data[259] = 0;
	r = sceSifCallRpc(&cd, 3, 0, _lih_data, i + 5, rdata, 4, 0, 0);
	if (r < 0)
		return -1;
	return rdata[0];
}
