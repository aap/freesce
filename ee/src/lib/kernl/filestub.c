/* filestub.c -- 1.0 host file service backend (libkernl member
 * filestub.o).
 *
 * The fs_* half of the "sim" device table entry: DRFP requests over
 * SIF RPC to the host file server (bind fno dev->bind_fno =
 * 0x80000001).  fs_init binds + spins; fs_open packs the path (256-
 * char cap) + the masked iob flag, RPC fno iob->dev->open_fno, and stores
 * the host fd in iob->unk20; close/lseek/read/write send the fd,
 * position, buffer and size with the per-operation fnos; the async
 * mode bit is (u_char)(iob->flag >> 8) >> 7.  The read/write intr functions
 * copy the reply blocks to their uncached destinations.  fs_ioctl
 * cmd 1 polls sceSifCheckStatRpc into *arg (1 = busy, 0 = done).
 *
 * Reversed from DTL-S12000 libkernl.a(filestub.o); built with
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
extern int sceSifCheckStatRpc(struct SifClient *);

static struct SifClient cd;
static u_int rdata[4] __attribute__((aligned(64)));
static u_char _open_data[272] __attribute__((aligned(64)));	/* [0..3]=masked flag [4..259]=path */
static u_int _close_data[4];	/* [0] = the host fd */
static u_int _lseek_data[8];	/* [0]=fd [1]=offset [2]=base */
static u_int _read_intr_data[12];	/* reply {size1,size2,dest1,dest2,..} */
static u_int _read_data[8];	/* [0]=fd [1]=pos [2]=buf [3]=size [4]=intr */
static u_int _write_data[9];	/* [0]=fd [1]=pos [2]=buf [3]=size [4]=n [5..8]=16B pad copy */

int fs_init(struct Dev *dev)
{
	int r, i;

	goto l_bind;
l_delay:
	for (i = 0x100000; i != -1; i--)
		;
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

static void fs_open_intr(int *d)
{
	int i;
	u_char *p, *s;

	d = (int *)(0x20000000 | (u_int)d);
	if (d[0] > 0) {
		s = (u_char *)(d + 4);
		p = (u_char *)(0x20000000 | (u_int)d[2]);
		for (i = 0; i < d[0]; i++)
			p[i] = s[i];
	}
	if (d[1] > 0) {
		s = (u_char *)(d + 8);
		p = (u_char *)(0x20000000 | (u_int)d[3]);
		for (i = 0; i < d[1]; i++)
			p[i] = s[i];
	}
}

int fs_open(struct Iob *iob, const u_char *path, int flag, int type)
{
	int r, i;
	if (iob->dev->client == 0)
		return -1;
	i = 0;
	_open_data[4] = path[0];
	if (path[0] != 0) {
		do {
			i++;
			if (i >= 256)
				break;
			_open_data[4 + i] = path[i];
		} while (path[i] != 0);
	}
	if (i == 256) {
		i = 255;
		_open_data[259] = 0;
	}
	*(u_int *)_open_data = iob->flag & 0x0fffffff;
	r = sceSifCallRpc((void *)iob->dev->client, iob->dev->open_fno, 0,
	                  _open_data, i + 5, rdata, 4, 0, 0);
	if (r < 0)
		return -1;
	iob->unk20 = rdata[0];
	return rdata[0];
}

int fs_close(struct Iob *iob)
{
	int r;
	if (iob->dev->client == 0)
		return -1;
	_close_data[0] = iob->unk20;
	r = sceSifCallRpc((void *)iob->dev->client, iob->dev->close_fno,
	                  (u_char)(iob->flag >> 8) >> 7,
	                  _close_data, 4, rdata, 4, 0, 0);
	if (r < 0)
		return -1;
	return rdata[0];
}

int fs_lseek(struct Iob *iob, int offset, int base)
{
	int r;
	if (iob->dev->client == 0)
		return -1;
	_lseek_data[0] = iob->unk20;
	_lseek_data[1] = offset;
	_lseek_data[2] = base;
	r = sceSifCallRpc((void *)iob->dev->client, iob->dev->lseek_fno,
	                  (u_char)(iob->flag >> 8) >> 7,
	                  _lseek_data, 12, rdata, 4, 0, 0);
	if (r < 0)
		return -1;
	return rdata[0];
}

static void fs_read_intr(int *d)
{
	int i;
	u_char *p, *s;

	d = (int *)(0x20000000 | (u_int)d);
	if (d[0] > 0) {
		s = (u_char *)(d + 4);
		p = (u_char *)(0x20000000 | (u_int)d[2]);
		for (i = 0; i < d[0]; i++)
			p[i] = s[i];
	}
	if (d[1] > 0) {
		s = (u_char *)(d + 8);
		p = (u_char *)(0x20000000 | (u_int)d[3]);
		for (i = 0; i < d[1]; i++)
			p[i] = s[i];
	}
}

int fs_read(struct Iob *iob, void *buf, int size)
{
	int r;
	if (iob->dev->client == 0)
		return -1;
	_read_data[0] = iob->unk20;
	_read_data[1] = iob->pos;
	_read_data[2] = (u_int)buf;
	_read_data[3] = size;
	_read_data[4] = (u_int)_read_intr_data;
	r = sceSifCallRpc((void *)iob->dev->client, iob->dev->read_fno,
	                  (u_char)(iob->flag >> 8) >> 7,
	                  _read_data, 20, rdata, 4, fs_read_intr,
	                  _read_intr_data);
	if (r < 0)
		return -1;
	return rdata[0];
}

int fs_write(struct Iob *iob, const void *buf, int size)
{
	int r, n, i;
	u_char *p;
	if (iob->dev->client == 0)
		return -1;
	_write_data[0] = iob->unk20;
	_write_data[1] = iob->pos;
	_write_data[2] = (u_int)buf;
	_write_data[3] = size;
	if (((u_int)buf & 0xf) != 0)
		n = 16 - ((u_int)buf & 0xf);
	else
		n = 0;
	if (size < n)
		n = size;
	_write_data[4] = n;
	p = (u_char *)(0x20000000 | (u_int)buf);
	for (i = 0; i < n; i++)
		((u_char *)(_write_data + 5))[i] = p[i];
	r = sceSifCallRpc((void *)iob->dev->client, iob->dev->write_fno,
	                  (u_char)(iob->flag >> 8) >> 7,
	                  _write_data, 36, rdata, 4, 0, 0);
	if (r < 0)
		return -1;
	return rdata[0];
}

int fs_ioctl(struct Iob *iob, int cmd, void *arg)
{
	if (cmd == 1) {
		if (sceSifCheckStatRpc((void *)iob->dev->client) == 0)
			*(u_int *)arg = 0;
		else
			*(u_int *)arg = cmd;
	}
	return 0;
}
