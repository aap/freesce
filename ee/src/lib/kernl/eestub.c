/* eestub.c -- 1.0 EE device/file layer (libkernl member eestub.o).
 *
 * The sce* front end over the device table: "sim" (fs_* backends in
 * filestub.o), "pads"/"pad" (pad_* backends in padstub.o) and the
 * catch-all "" entry (all _nodev).  Reversed from the DTL-S12000
 * libkernl.a member, built with 2.9-ee-990721 (the 1.0 builder).
 *
 * Quirks (verbatim): get_dev matches a device as soon as its name
 * ends -- "simfoo" opens device "sim".  sceIoctl returns 1 on
 * success / 0 on error (errno set), not the backend's result.  The
 * fd is (iob - _iob) | 0x10000 with the 36-byte stride (the ref
 * object shows a mult by 0x38e38e39 followed by sra 2 on the BYTE
 * difference -- the /36 expansion without its mfhi -- so the fd
 * round-trips only for index 0 in this vintage; the TOOL corpus
 * later rewrote the table to 16-byte iobs and >>4).
 */
typedef unsigned int u_int;

struct Iob {
    u_int flag;		/* allocated marker + open flags | 0x10000000 */
    u_int unk4;		/* written by the fs_* backend */
    int   pos;		/* file position */
    int   type;		/* dev->type; bit 0 = position-tracking device */
    int   err;		/* error code from the backend */
    u_int unk20;
    struct Dev *dev;
    u_int unk28;
    u_int unk32;
};

struct Dev {
    const char *name;	/* 0x00 */
    int   type;		/* 0x04 */
    int   refcnt;	/* 0x08 */
    int   opened;	/* 0x0c */
    int (*init)(struct Dev *);	/* 0x10 */
    u_int init_fno;	/* 0x14 -- SIF server number (0x80000001 fs) */
    u_int unk18;
    int   init_code;	/* 0x1c */
    int (*open)(struct Iob *, const char *, int, int); /* 0x20 */
    u_int open_fno;	/* 0x24 */
    int (*close)(struct Iob *);	/* 0x28 */
    u_int close_fno;	/* 0x2c */
    int (*read)(struct Iob *, void *, int);	/* 0x30 */
    u_int read_fno;	/* 0x34 */
    int (*write)(struct Iob *, const void *, int); /* 0x38 */
    u_int write_fno;	/* 0x3c */
    int (*lseek)(struct Iob *, int, int);	/* 0x40 */
    u_int lseek_fno;	/* 0x44 */
    int (*ioctl)(struct Iob *, int, void *);	/* 0x48 */
    u_int ioctl_fno;	/* 0x4c */
};

extern int fs_init(struct Dev *);
extern int fs_open(struct Iob *, const char *, int, int);
extern int fs_close(struct Iob *);
extern int fs_read(struct Iob *, void *, int);
extern int fs_write(struct Iob *, const void *, int);
extern int fs_lseek(struct Iob *, int, int);
extern int fs_ioctl(struct Iob *, int, void *);
extern int pad_init(struct Dev *);
extern int pad_open(struct Iob *, const char *, int, int);
extern int pad_close(struct Iob *);
extern int pad_read(struct Iob *, void *, int);
extern int pad_ioctl(struct Iob *, int, void *);
extern void sceSifInitRpc(u_int);
extern int sceSifWriteBackDCache(void *, int);

static int _nodev(struct Dev *dev);
static int _nulldev(struct Dev *dev);

static struct Dev _device_tabel[4] = {
	{ "sim", 1, 0, 0, fs_init, 0x80000001, 0, 1,
	  fs_open, 2, fs_close, 4, fs_read, 5, fs_write, 3,
	  fs_lseek, 0, fs_ioctl, 0 },
	{ "pads", 2, 0, 0, pad_init, 0x80000002, 0, 3,
	  pad_open, 4, pad_close, 0, pad_read, 0, _nodev, 0,
	  _nodev, 0, pad_ioctl, 0 },
	{ "pad", 2, 0, 0, pad_init, 0x80000002, 0, 1,
	  pad_open, 2, pad_close, 0, pad_read, 0, _nodev, 0,
	  _nodev, 0, pad_ioctl, 0 },
	{ "", 0, 0, 0, _nodev, 0, 0, 0,
	  _nodev, 0, _nodev, 0, _nodev, 0, _nodev, 0,
	  _nodev, 0, _nodev, 0 },
};
static int _iob_init = 1;
static int _sif_init_flg = 0;

static int _nodev(struct Dev *dev)
{
	static int lflag[2];	/* vestigial in the original (bss@0) */
	dev->init = (int (*)(struct Dev *))6;
	return -1;
}

static int _nulldev(struct Dev *dev)
{
	return 0;
}

static struct Iob _iob[16];
static int errno;

static struct Iob *new_iob(void)
{
	struct Iob *p;

	if (_iob_init != 0) {
		for (p = _iob; p < _iob + 16; p++)
			p->flag = 0;
		_iob_init = 0;
	}
	for (p = _iob; p < _iob + 16; p++) {
		if (p->flag == 0)
			return p;
	}
	return 0;
}

static struct Iob *get_iob(int fd)
{
	if ((u_int)fd >= 16)
		return 0;
	return &_iob[fd];
}

static struct Dev *get_dev(const char *path)
{
	struct Dev *d;
	const char *n, *p;

	d = _device_tabel;
	n = _device_tabel[0].name;
	if (*n == 0)
		goto l_ret0;
	p = path;
	for (;;) {
		if (*n == 0)
			return d;
		if (*n == *p) {
			n++;
			p++;
		} else {
			d++;
			n = d->name;
			if (*n == 0)
				goto l_ret0;
			p = path;
		}
	}
l_ret0:
	return 0;
}

int sceOpen(const char *path, int flag)
{
	struct Iob *iob;
	struct Dev *dev;
	int (*op)(struct Iob *, const char *, int, int);
	int r;

	if (_sif_init_flg == 0) {
		sceSifInitRpc(0);
		_sif_init_flg = 1;
	}
	__asm__("di");
	iob = new_iob();
	__asm__("ei");
	if (iob == 0) {
		errno = 24;
		return -1;
	}
	dev = get_dev(path);
	if (dev == 0) {
		errno = 19;
		iob->flag = 0;
		return -1;
	}
	if (dev->opened == 0) {
		if (dev->init != _nulldev) {
			dev->init(dev);
			dev->opened = 1;
		}
	}
	op = dev->open;
	iob->dev = dev;
	iob->flag = (u_int)flag | 0x10000000;
	iob->unk28 = 0;
	iob->type = dev->type;
	dev->refcnt++;
	r = op(iob, path, flag, dev->type);
	if (r < 0) {
		errno = iob->err;
		iob->flag = 0;
		return -1;
	}
	iob->pos = 0;
	return (int)(iob - _iob) | 0x10000;
}

int sceClose(int fd)
{
	struct Iob *iob = get_iob(fd & ~0x10000);
	int r;

	if (iob == 0 || iob->flag == 0) {
		errno = 9;
		return -1;
	}
	r = iob->dev->close(iob);
	iob->dev->refcnt--;
	iob->flag = 0;
	if (r != 0) {
		errno = iob->err;
		return -1;
	}
	return fd;
}

int sceRead(int fd, void *buf, int size)
{
	struct Iob *iob = get_iob(fd & ~0x10000);
	int r;

	if (iob == 0 || iob->flag == 0) {
		errno = 9;
		return -1;
	}
	if (!(iob->flag & 0x20000000))
		sceSifWriteBackDCache(buf, size);
	r = iob->dev->read(iob, buf, size);
	if (r > 0 && (iob->type & 1))
		iob->pos += r;
	if (r < 0)
		errno = iob->err;
	return r;
}

int sceWrite(int fd, const void *buf, int size)
{
	struct Iob *iob = get_iob(fd & ~0x10000);
	int r;

	if (iob == 0 || iob->flag == 0) {
		errno = 9;
		return -1;
	}
	if (!(iob->flag & 0x20000000))
		sceSifWriteBackDCache((void *)buf, size);
	r = iob->dev->write(iob, buf, size);
	if (r > 0 && (iob->type & 1))
		iob->pos += r;
	if (r < 0)
		errno = iob->err;
	return r;
}

int sceLseek(int fd, int offset, int base)
{
	struct Iob *iob = get_iob(fd & ~0x10000);

	if (iob == 0 || iob->flag == 0) {
		errno = 9;
		return -1;
	}
	if (base == 1)
		goto l_add;
	if (base < 2) {
		if (base == 0)
			goto l_set;
		goto l_err;
	}
	if (base == 2)
		goto l_end;
	goto l_err;
l_set:
	iob->pos = offset;
	goto l_ret;
l_add:
	iob->pos += offset;
	goto l_ret;
l_end:
	iob->pos = iob->dev->lseek(iob, offset, 2);
	goto l_ret;
l_err:
	errno = 22;
	iob->err = 22;
	return -1;
l_ret:
	return iob->pos;
}

int sceIoctl(int fd, int cmd, void *arg)
{
	struct Iob *iob = get_iob(fd & ~0x10000);
	int r;

	if (iob == 0 || iob->flag == 0) {
		errno = 9;
		return -1;
	}
	r = iob->dev->ioctl(iob, cmd, arg);
	if (r < 0) {
		errno = iob->err;
		return 0;
	}
	return 1;
}
