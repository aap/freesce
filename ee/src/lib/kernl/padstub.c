/* padstub.c -- 1.0 "pads"/"pad" device backend (libkernl member
 * padstub.o).
 *
 * The pad_* half of the device table's pad entries; the sce* front
 * end lives in eestub.o.  pad_init binds the IOP pad server (fno
 * dev->bind_fno = 0x80000002), spins until the server answers, and
 * stashes the client pointer in dev->client; pad_open/pad_close send
 * their RPCs with the per-device fnos from dev->open_fno /
 * dev->open_fno; pad_read copies 24 bytes from the uncached alias of
 * _scePadBuffer (the IOP DMA'd the pad state there); pad_ioctl cmd 1
 * returns that uncached address.
 *
 * Reversed from DTL-S12000 libkernl.a(padstub.o); built with
 * 2.9-ee-990721 (make kernl-check).
 */
#include "devtab.h"

struct SifClient {		/* 1.0 sceSifClientData: 40 bytes, server @36 */
	u_int sdat[2];		/* 0x00 */
	u_int rdat[2];		/* 0x08 */
	void *buff;		/* 0x10 */
	void *cbuf;		/* 0x14 */
	u_int pad0;		/* 0x18 */
	u_int pad1;		/* 0x1c */
	u_int pad2;		/* 0x20 */
	void *server;		/* 0x24 */
};

extern int printf(const char *, ...);
extern int sceSifBindRpc(struct SifClient *, int, int);
extern int sceSifCallRpc(struct SifClient *, int, int, void *, int,
                         void *, int, void *, void *);
extern void sceSifWriteBackDCache(void *, int);

static struct SifClient cd;
static u_int _scePadBuffer[16] __attribute__((aligned(64)));
static u_int _open_data[2];

int pad_init(struct Dev *dev)
{
	int r, i;

	goto l_bind;
l_delay:
	i = 0x100000;
	do {
		i--;
	} while (i != -1);
l_bind:
	r = sceSifBindRpc(&cd, dev->bind_fno, 0);
	if (r < 0) {
		printf("bind errr\n");
		for (;;)
			;
	}
	if (cd.server == 0)
		goto l_delay;
	dev->client = (u_int)&cd;
	return 0;
}

int pad_open(struct Iob *iob, const char *path, int flag, int type)
{
	uint128_t *p = (uint128_t *)_scePadBuffer;
	int r;

	_open_data[0] = (u_int)_scePadBuffer;
	p[0] = 0;
	p[1] = 0;
	p[2] = 0;
	p[3] = 0;
	_open_data[1] = 8;
	sceSifWriteBackDCache(_scePadBuffer, 64);
	r = sceSifCallRpc((void *)iob->dev->client, iob->dev->open_fno, 0,
	                  _open_data, 8, 0, 0, 0, 0);
	if (r < 0)
		return -1;
	return 0;
}

int pad_close(struct Iob *iob)
{
	int r;

	r = sceSifCallRpc((void *)iob->dev->client, iob->dev->close_fno, 0,
	                  0, 0, 0, 0, 0, 0);
	if (r < 0)
		return -1;
	return 0;
}

int pad_read(struct Iob *iob, void *buf, int size)
{
	struct PadData { u64 w0, w1, w2; } __attribute__((packed));
	struct PadData *p, *u;

	p = buf;
	u = (struct PadData *)(0x20000000 | (u_int)_scePadBuffer);
	*p = *u;
	return size;
}

int pad_ioctl(struct Iob *iob, int cmd, void *arg)
{
	if (cmd == 1)
		*(u_int *)arg = 0x20000000 | (u_int)_scePadBuffer;
	return 0;
}
