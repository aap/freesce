/* devtab.h -- internal: the 1.0 device/file layer structures shared by
 * eestub.c (the sce* front end) and padstub.c (the pad_* backend).
 *
 * The Dev struct is the 80-byte device-table slot.  Each operation is
 * a (function, fno) pair where the backend decides the meaning of the
 * fno half: the sim device stores DRFP fnos, the pad devices store
 * per-command RPC fnos (open at +0x1c, close at +0x24).  The +0x18
 * word is the backend's private slot -- both backends store their SIF
 * client pointer there at init.
 *
 * NOT installed; kernel-internal only (SCE's 1.0 sources carried
 * their own copies, we share one).
 */
#ifndef _KERNL_DEVTAB_H
#define _KERNL_DEVTAB_H

typedef unsigned int u_int;
typedef unsigned long u_long;
typedef unsigned long long u64;
typedef unsigned char u_char;
typedef unsigned int uint128_t __attribute__((mode(TI)));

struct Iob {
	u_int flag;		/* allocated marker + open flags | 0x10000000 */
	u_int unk4;		/* written by the fs_* backend */
	int   pos;		/* file position */
	int   type;		/* dev->type; bit 0 = "device keeps position" */
	int   err;		/* backend error code (read into errno) */
	u_int unk20;
	struct Dev *dev;	/* the owning device */
	u_int unk28;
	u_int unk32;
};

struct Dev {
	char  *name;		/* 0x00 */
	int    type;		/* 0x04 */
	int    refcnt;		/* 0x08 */
	int    opened;		/* 0x0c */
	int  (*init)(struct Dev *);	/* 0x10 */
	u_int  bind_fno;	/* 0x14 (the SIF bind server fno) */
	u_int  client;		/* 0x18 (the SIF client ptr, set at init) */
	u_int  open_fno;	/* 0x1c (pad: the open RPC fno) */
	int  (*open)(struct Iob *, const char *, int, int);	/* 0x20 */
	u_int  close_fno;	/* 0x24 (pad: the close RPC fno) */
	int  (*close)(struct Iob *);	/* 0x28 */
	u_int  read_fno;	/* 0x2c */
	int  (*read)(struct Iob *, void *, int);	/* 0x30 */
	u_int  write_fno;	/* 0x34 */
	int  (*write)(struct Iob *, void *, int);	/* 0x38 */
	u_int  lseek_fno;	/* 0x3c */
	int  (*lseek)(struct Iob *, int, int);	/* 0x40 */
	u_int  unk44;		/* 0x44 */
	int  (*ioctl)(struct Iob *, int, void *);	/* 0x48 */
	u_int  unk4c;		/* 0x4c */
};

#endif /* _KERNL_DEVTAB_H */
