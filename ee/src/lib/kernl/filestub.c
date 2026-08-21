/* filestub.c -- 2.0 EE-side file I/O front end (libkernl member
 * filestub.o).  Replaces 1.0's split: eestub.c's sce* dispatch layer
 * (device table, new_iob/get_iob) is folded directly into this
 * member, and its fs_* backend grows into the public sce* family
 * itself -- there is no device table anymore, no "pads"/"pad"/""
 * entries, and no indirection through function pointers: sceOpen
 * etc. talk straight to the host file server (bind id 0x80000001,
 * same as 1.0's "sim" device) with a hardcoded fno per operation
 * (open=0, close=1, read=2, write=3, lseek=4).
 *
 * struct Iob shrinks from 1.0's 36 bytes to 16: just the host fd and
 * the flag word survive from what this member touches (the trailing
 * 8 bytes are never read or written by any function reversed here,
 * kept as reserved rather than assumed dead).  sceOpen's return value
 * is also simpler: a plain 0..15 index, not 1.0's `index | 0x10000`.
 *
 * Every RPC-issuing entry point shares one big scratch buffer
 * (_send_data, sized for sceOpen's masked-flag-plus-1024-byte-path
 * request, the largest use) and one small aligned(64) reply buffer
 * (_rcv_data) -- the same "one shared buffer per member" idiom
 * eeloadfile.o already established, not five separate named arrays
 * like 1.0's filestub.c had (no more per-operation `pos` field to
 * send either -- lseek/read/write no longer transmit a file
 * position at all, matching sceLseek always going over RPC now
 * rather than doing local position arithmetic the way 1.0's eestub.c
 * did for SEEK_SET/SEEK_CUR).
 *
 * sceFsInit does a version handshake identical in shape to
 * eeloadfile.o's _lf_bind: bind, then a one-shot fno=0xff RPC whose
 * 4-byte reply is cached and later compared (_fs_version) against
 * __ps2_klibinfo__+12.  errno is untouched anywhere in this member
 * (confirmed: no relocation to it) -- every entry point returns its
 * error code directly instead of 1.0's "set errno, return -1".
 *
 * new_iob brackets its scan with the same verified-disable bracket
 * (`di; sync.p; retry until Status.EIE clears`, then unconditional
 * `ei`) already landed this session in cache.c/tty.c, replacing 1.0's
 * eestub.c doing the di/ei *around* the call instead of inside it.
 *
 * Reversed from DTL-S12010 libkernl.a(filestub.o); built with
 * 2.9-ee-990721 (make kernl-check).
 */
#include "libkernl.h"
#include "sifdev.h"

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

struct Iob {			/* 2.0 shape: 16 bytes, down from 1.0's 36 */
	int   fd;		/* the host-side file descriptor */
	u_int flag;		/* allocated marker | caller's open flags */
	u_int reserved[2];	/* untouched by any function reversed here */
};

extern int sceSifInitRpc(u_int);
extern int sceSifBindRpc(struct SifClient *, int, int);
extern int sceSifCallRpc(struct SifClient *, int, int, void *, int,
                         void *, int, void *, void *);
extern int sceSifCheckStatRpc(struct SifClient *);
extern int sceSifWriteBackDCache(void *, int);
extern int   memcmp(const void *, const void *, u_int);
extern void *memcpy(void *, const void *, u_int);
extern void *memset(void *, int, u_int);

extern char __ps2_klibinfo__[];

static int _fs_init_flg = 0;
static u_char _send_data[1028];
static u_int _rcv_data[4] __attribute__((aligned(64)));
static u_char _intr_data[144] __attribute__((aligned(64)));
static struct Iob _iob[16];
static struct SifClient _cd;
static u_char _fsversion[4];

static struct Iob *
new_iob(void)
{
	struct Iob *p;

	do {
		__asm__ volatile("di\n\tsync.p" ::: "memory");
	} while (_fs_eie());
	for (p = _iob; p < _iob + 16; p++) {
		if (p->flag == 0) {
			p->flag = 0x10000000;
			__asm__ volatile("ei" ::: "memory");
			return p;
		}
	}
	__asm__ volatile("ei" ::: "memory");
	return 0;
}

static struct Iob *
get_iob(int fd)
{
	if ((u_int)fd >= 16)
		return 0;
	return &_iob[fd];
}

static int
_fs_version(void)
{
	return memcmp(_fsversion, __ps2_klibinfo__ + 12, 4);
}

int
sceFsReset(void)
{
	_fs_init_flg = 0;
	memset(_fsversion, 0, 4);
	return 0;
}

int
sceFsInit(void)
{
	int r, i;
	struct Iob *p;

	sceSifInitRpc(0);
	goto l_bind;
l_delay:
	i = 0x100000;
	do {
		i--;
	} while (i != -1);
l_bind:
	r = sceSifBindRpc(&_cd, 0x80000001, 0);
	if (r < 0)
		return -1;
	if (_cd.server == 0)
		goto l_delay;
	for (p = _iob; p < _iob + 16; p++)
		p->flag = 0;
	sceSifWriteBackDCache(_intr_data, 64);
	r = sceSifCallRpc(&_cd, 0xff, 0, 0, 0, _rcv_data, 4, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	memcpy(_fsversion, _rcv_data, 4);
	_fs_init_flg = 1;
	return 0;
}

int
sceOpen(const char *path, int flag)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob;
	int r, i;

	if (_fs_init_flg == 0)
		sceFsInit();
	if (_fs_version() != 0)
		return -SCE_EVERSIONMISS;
	iob = new_iob();
	if (iob == 0)
		return -SCE_ENODEV;
	i = 0;
	_send_data[4] = path[0];
	if (path[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[4 + i] = path[i];
		} while (path[i] != 0);
	}
	if (i == 1024) {
		i = 1023;
		_send_data[1027] = 0;
	}
	sd[0] = (u_int)flag & 0x0fffffff;
	r = sceSifCallRpc(&_cd, 0, 0, _send_data, i + 5, _rcv_data, 4, 0, 0);
	if (r < 0)
		return -1;
	if (_rcv_data[0] < 0) {
		iob->flag = 0;
		return _rcv_data[0];
	}
	iob->fd = _rcv_data[0];
	iob->flag |= (u_int)flag;
	return (int)(iob - _iob);
}

int
sceClose(int fd)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	int r;

	if (_fs_init_flg == 0)
		return -1;
	if (iob == 0)
		return -SCE_EBADF;
	if (iob->flag == 0)
		return -SCE_EBADF;
	sd[0] = iob->fd;
	r = sceSifCallRpc(&_cd, 1, 0, _send_data, 4, _rcv_data, 4, 0, 0);
	if (r < 0)
		return -1;
	iob->flag = 0;
	return _rcv_data[0];
}

int
sceLseek(int fd, int offset, int base)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	int r;

	if (_fs_init_flg == 0)
		return -1;
	if (iob == 0)
		return -SCE_EBADF;
	if (iob->flag == 0)
		return -SCE_EBADF;
	sd[0] = iob->fd;
	sd[1] = offset;
	sd[2] = base;
	r = sceSifCallRpc(&_cd, 4, (u_char)((uint64_t)iob->flag >> 8) >> 7,
	                  _send_data, 12, _rcv_data, 4, 0, 0);
	if (r < 0)
		return -1;
	{
		u_int f = iob->flag & 0x8000;
		if (f != 0)
			return f;
	}
	return _rcv_data[0];
}

static void
fs_read_intr(int *d)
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
		s = (u_char *)(d + 20);
		p = (u_char *)(0x20000000 | (u_int)d[3]);
		for (i = 0; i < d[1]; i++)
			p[i] = s[i];
	}
}

int
sceRead(int fd, void *buf, int size)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	int r, mode;

	if (_fs_init_flg == 0)
		return -1;
	if (iob == 0)
		return -SCE_EBADF;
	if (iob->flag == 0)
		return -SCE_EBADF;
	sd[0] = iob->fd;
	sd[1] = (u_int)buf;
	sd[2] = size;
	sd[3] = (u_int)_intr_data;
	mode = (iob->flag & 0x8000) != 0;
	if ((iob->flag & 0x20000000) == 0)
		sceSifWriteBackDCache(buf, size);
	sceSifWriteBackDCache(_intr_data, 144);
	sceSifWriteBackDCache(_send_data, 16);
	r = sceSifCallRpc(&_cd, 2, mode, _send_data, 16, _rcv_data, 4, fs_read_intr,
	                  _intr_data);
	if (r < 0)
		return -1;
	{
		u_int f = iob->flag & 0x8000;
		if (f != 0)
			return f;
	}
	return _rcv_data[0];
}

int
sceWrite(int fd, const void *buf, int size)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	int r, n, mode;
	u_char *p;

	if (_fs_init_flg == 0)
		return -1;
	if (iob == 0)
		return -SCE_EBADF;
	if (iob->flag == 0)
		return -SCE_EBADF;
	sd[0] = iob->fd;
	sd[2] = size;
	if (((u_int)buf & 0xf) != 0)
		n = 16 - ((u_int)buf & 0xf);
	else {
		sd[1] = (u_int)buf;
		n = 0;
	}
	if (size < n)
		n = size;
	mode = (iob->flag & 0x8000) != 0;
	if ((iob->flag & 0x20000000) == 0)
		sceSifWriteBackDCache((void *)buf, size);
	buf = (const void *)(0x20000000 | (u_int)buf);
	sd[3] = n;
	p = (u_char *)buf;
	if (n > 0) {
		int i;
		for (i = 0; i < n; i++)
			_send_data[16 + i] = p[i];
	}
	r = sceSifCallRpc(&_cd, 3, mode, _send_data, 32, _rcv_data, 4, 0, 0);
	if (r < 0)
		return -1;
	{
		u_int f = iob->flag & 0x8000;
		if (f != 0)
			return f;
	}
	return _rcv_data[0];
}

int
sceIoctl(int fd, int cmd, void *arg)
{
	struct Iob *iob = get_iob(fd);

	if (_fs_init_flg == 0)
		return -1;
	if (iob == 0)
		return -SCE_EBADF;
	if (iob->flag == 0)
		return -SCE_EBADF;
	if (cmd == 1) {
		if (sceSifCheckStatRpc(&_cd) == 0)
			*(u_int *)arg = 0;
		else
			*(u_int *)arg = cmd;
		return 0;
	}
	if ((iob->flag & 0x8000) != 0)
		return 0;
	return _rcv_data[0];
}
