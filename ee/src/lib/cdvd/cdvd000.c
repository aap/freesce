/*
 * libcdvd state machine - reverse engineered from scelibs/cdvd000.o
 * ("PsIIlibcdvd 3000").
 *
 * Object layout to compare against, for reference (SCE toolchain):
 *
 *   .data    __ps2_libinfo__ @0x00 (16), SCE_CD_debug @0x10, cb_thid @0x14,
 *            scmd_sema_keep_cmd @0x18, ncmd_sema_keep_cmd @0x1c,
 *            cb_semid @0x20 (-1), Init_seq @0x24, _sceCd_ncmd_semid @0x28
 *            (-1), _sceCd_scmd_semid @0x2c (-1), _sceCd_rcmd_semid @0x30
 *            (-1), _sceCd_c_cb_sem @0x34, _sceCd_ee_read_mode @0x38,
 *            _ncmd_bind @0x3c (-1), _sceCd_old_module @0x40 (1),
 *            _sceCd_CdInit_ON @0x44, _icmd_bind @0x48 (-1), _sf_bind @0x4c
 *            (-1), _scmd_dr_bind @0x50 (-1), _scmd_bind @0x54 (-1),
 *            _it_bind @0x58 (-1), c_cnt @0x5c, sceCdCbfunc_num @0x60,
 *            sceCdCbfunc_number @0x64, _sceCd_ncmdrdata @0x80 (128),
 *            _sceCd_ncmdsdata @0x100 (4096), _sceCd_rd_intr_data @0x1100
 *            (192), _sceCd_Read_cur_pos @0x11c0, _sceCd_cd_ncmd @0x11d0
 *            (client 0x28 + scmdrdata 0x440 @0x30 + scmdsdata 0x440 @0x470
 *            + rcmdrdata 0x100 @0x8b0), _sceCd_cd_scmd @0x1b80 (client)
 *   .bss     sceCdCbfunc @0x00, sceCdCb_Gp @0x04, sceCdPoffCbfunc @0x08,
 *            sceCdCbPoff_Gp @0x0c, sceCdPoffCbdata @0x10,
 *            sceCdPoffCbfunc_num @0x14, cb_tp @0x18 (ThreadParam, 48),
 *            _sf_data @0x80 (300), sfrdata @0x1c0 (40), cdrdsf @0x200
 *            (client), cdit @0x228 (client), cddr @0x250 (client),
 *            _i_mode @0x280, _dr_mode @0x290
 *   .rodata  "sceCdCbfunc= %d " @0x00, "sceCdCbfunc_num= %d\n" @0x10,
 *            "SceCdCallbackThread" @0x28, sema names "SceCdNcmdSema" etc.
 *            @0x40/0x50/0x60/0x70, "Libcdvd bind err CdSearchFile\n" @0x88,
 *            "ee call cmd search %s\n" @0xa8, "search name %s\n" @0xc0,
 *            "search size %d\n" @0xd0, "search loc lbn %d\n" @0xe0,
 *            "Ncmd fail sema cur_cmd:%d keep_cmd:%d\n" @0xf8,
 *            "Libcdvd bind err N CMD\n" @0x120, "N cmd wait\n" @0x138,
 *            "S cmd wait\n" @0x148,
 *            "Scmd fail sema cur_cmd:%d keep_cmd:%d\n" @0x158,
 *            "Libcdvd bind err S cmd\n" @0x180,
 *            "Libcdvd bind err %d CD_Init %d\n" @0x198, "Libcdvd Exit\n"
 *            @0x1b8, "OLD DiskReady Call\n" @0x1c8,
 *            "Libcdvd bind err CdDiskReady\n" @0x1e0,
 *            "DiskReady ended\n" @0x200, "NEW DiskReady Call\n" @0x218
 *
 * The IOP side is rom0 CDVDMAN/CDVDFSV.  Six servers are bound:
 *   0x80000592 init, 0x80000593 scmd, 0x80000595 ncmd, 0x80000597
 *   searchfile, 0x8000059a diskready (scmd), 0x8000059c diskready (rcmd).
 *
 * Command flow: the ncmd/scmd wrappers take the matching sema, call
 * _sceCd_ncmd_prechk/_sceCd_scmd_prechk (which store the command in the
 * keep_cmd word and wait for the previous command via sceCdSync/sceCdSyncS),
 * fill the send buffer, then sceSifCallRpc with _sceCd_cd_callback (or
 * _sceCd_cd_read_intr for reads) as the end function.  The end function
 * clears _sceCd_c_cb_sem, which sceCdSync(0) spins on; only stream
 * completions (func number 11) additionally signal the semas and wake the
 * callback thread.
 */

#include "libcdvd_i.h"

#ifdef __ee__
typedef struct ThreadParam cd_threadparam;
#define CD_TPENTRY(tp, f)	((tp).entry = (void (*)(void *))(f))
#define CD_TPSTACK(tp, s)	((tp).stack = (s))
#define CD_TPSIZE(tp, n)	((tp).stackSize = (n))
#define CD_TPGP(tp, g)		((tp).gpReg = (g))
#define CD_TPPRIO(tp, p)	((tp).initPriority = (p))
#define CD_TPNAME(tp, n)	((tp).option = (u_int)(n))
#else
/* ps2sdk's ee_thread_t layout; CreateThread is called through the SCE
 * prototype (same pointer ABI, field layout differs) */
typedef struct {
	void (*func)(void *);
	void *stack;
	int stack_size;
	void *gp_reg;
	int initial_priority;
} cd_threadparam;
#define CD_TPENTRY(tp, f)	((tp).func = (f))
#define CD_TPSTACK(tp, s)	((tp).stack = (s))
#define CD_TPSIZE(tp, n)	((tp).stack_size = (n))
#define CD_TPGP(tp, g)		((tp).gp_reg = (g))
#define CD_TPPRIO(tp, p)	((tp).initial_priority = (p))
#define CD_TPNAME(tp, n)	((void)0)
#endif

/* SemaParam has the same layout in both toolchains (the sema's debug name
 * is carried in the option field). */
typedef struct {
	int currentCount;
	int maxCount;
	int initCount;
	int numWaitThreads;
	uint32_t attr;
	uint32_t option;
} cd_semaparam;

/* server ids of the IOP side */
#define CD_RPC_INIT		0x80000592
#define CD_RPC_SCMD		0x80000593
#define CD_RPC_NCMD		0x80000595
#define CD_RPC_SEARCHFILE	0x80000597
#define CD_RPC_DR_SCMD		0x8000059a
#define CD_RPC_DR_RCMD		0x8000059c

/* the power-off SIF command */
#define CD_SIFCMD_POFF		0x80000012

/* the stream completion func number, see _sceCd_cd_callback */
#define CD_FUNC_STREAM		11

/*
 * The ERX library-info tag.  Nothing references it, so a compiler newer than
 * the SDK's drops it unless told to keep it -- and it has to stay, because it
 * is what identifies the module.
 *
 * The original keeps zero-initialized state in .data, not .bss (its
 * compiler defaulted that way).  All .data-bound objects are pinned to
 * .data with an explicit section attribute -- declared in one block, the
 * layout below is byte-identical to the original's .data under
 * TOOLCHAIN=sce (gcc 15 reorders initialised scalars after the zeroed
 * arrays; nothing references these objects by offset, so the ps2dev
 * permutation is harmless).  The pads fill the slots of the objects
 * that differ between the sections.
 */
#define CD_DATA __attribute__((section(".data")))

#if defined(__GNUC__) && __GNUC__ >= 4
__attribute__((used))
#endif
static char __ps2_libinfo__[16] CD_DATA = "PsIIlibcdvd 3000";	/* 0x00 */

int SCE_CD_debug CD_DATA = 0;					/* 0x10 */
static int cb_thid CD_DATA = 0;			/* 0x14: callback thread id */
static int scmd_sema_keep_cmd CD_DATA = 0;	/* 0x18: scmd in flight */
static int ncmd_sema_keep_cmd CD_DATA = 0;	/* 0x1c: ncmd in flight */
static int cb_semid CD_DATA = -1;		/* 0x20: callback thread semaphore */
static int Init_seq CD_DATA = 0;		/* 0x24: 1 while sceCdInit runs */
int _sceCd_ncmd_semid CD_DATA = -1;		/* 0x28 */
int _sceCd_scmd_semid CD_DATA = -1;		/* 0x2c */
int _sceCd_rcmd_semid CD_DATA = -1;		/* 0x30 */
int _sceCd_c_cb_sem CD_DATA = 0;		/* 0x34: command completion flag */
int _sceCd_ee_read_mode CD_DATA = 0;		/* 0x38 */
static int _ncmd_bind CD_DATA = -1;		/* 0x3c */
int _sceCd_old_module CD_DATA = 1;		/* 0x40: set by the old DiskReady path */
int _sceCd_CdInit_ON CD_DATA = 0;		/* 0x44 */
static int _icmd_bind CD_DATA = -1;		/* 0x48 */
static int _sf_bind CD_DATA = -1;		/* 0x4c */
static int _scmd_dr_bind CD_DATA = -1;		/* 0x50 */
static int _scmd_bind CD_DATA = -1;		/* 0x54 */
static int _it_bind CD_DATA = -1;		/* 0x58 */
static int c_cnt CD_DATA = 0;	/* 0x5c: sceCdInit call count (gcc names it c_cnt.66) */
int sceCdCbfunc_num CD_DATA = 0;		/* 0x60: last func number */
int sceCdCbfunc_number CD_DATA = 0;		/* 0x64: its copy for the callback thread */

uint8_t _sceCd_ncmdrdata[0x80]
    __attribute__((aligned(64), section(".data"))) = { 0 };		/* 0x80 */
uint8_t _sceCd_ncmdsdata[0x1000] CD_DATA = { 0 };		/* 0x100 */
uint8_t _sceCd_rd_intr_data[0x90] CD_DATA = { 0 };	/* 0x1100, 144 used */
uint32_t _sceCd_Read_cur_pos CD_DATA __attribute__((aligned(64))) = 0;	/* 0x11c0 */

/*
 * The ncmd client and the scmd/ncmd data buffers it works through, all
 * globals in the original (the scmd wrappers reference the buffers by
 * name).
 */
cd_sifclient _sceCd_cd_ncmd
    __attribute__((aligned(16), section(".data"))) = { 0 };	/* 0x11d0 */
uint8_t _sceCd_scmdrdata[0x440]
    __attribute__((aligned(16), section(".data"))) = { 0 };	/* 0x1200 */
uint8_t _sceCd_scmdsdata[0x440] CD_DATA = { 0 };		/* 0x1640 */
uint8_t _sceCd_rcmdrdata[0x100] CD_DATA = { 0 };		/* 0x1a80 */

cd_sifclient _sceCd_cd_scmd CD_DATA = { 0 };		/* 0x1b80 */

/*
 * The bss layout, matching the original's: the pads fill the slots taken
 * by .data objects above (the offset constants in the code are the same
 * either way).
 */
static void (*sceCdCbfunc)(int);	/* 0x00 */
static void *sceCdCb_Gp;		/* 0x04 */
static void (*sceCdPoffCbfunc)(void *);	/* 0x08 */
static void *sceCdCbPoff_Gp;		/* 0x0c */
static void *sceCdPoffCbdata;		/* 0x10 */
static int sceCdPoffCbfunc_num;		/* 0x14 */
static cd_threadparam cb_tp;		/* 0x18 (ThreadParam, 48) */

/* search file send buffer: name @+36, dest @+292, layer @+296, 300 bytes */
static uint8_t _sf_data[0x12c] __attribute__((aligned(64)));	/* 0x80 */
static uint8_t sfrdata[0x28] __attribute__((aligned(64)));	/* 0x1c0 */
static cd_sifclient cdrdsf __attribute__((aligned(64)));	/* 0x200 */
static cd_sifclient cdit;		/* 0x228 */
static cd_sifclient cddr;		/* 0x250 */
static uint32_t _i_mode __attribute__((aligned(16)));	/* 0x280 */
static uint32_t _dr_mode __attribute__((aligned(16)));	/* 0x290 */

#define CD_UNCACHED(p)	((volatile uint32_t *)(0x20000000 | (uintptr_t)(p)))

/* bind retry pacing, like the original's inline busy loop (0x100000) */
#define cd_delay() \
	do { \
		int _i; \
		for (_i = 0x100000; _i != -1; _i--) \
			__asm__ volatile(""); \
	} while (0)

/* $gp save/load, as the original does it (gp is a register, not a symbol) */
#define CD_GPSAVE(v)	__asm__ volatile("move %0, $28" : "=r"(v))
#define CD_GPLOAD(m)	__asm__ volatile("lw $28, %0" : : "m"(m))
#define CD_GPSET(v)	__asm__ volatile("move $28, %0" : : "r"(v))

static void cmd_sem_init(void);
static void cdvd_exit(void);
static void _sceCd_Poff_Intr(void *, void *);
static int PowerOffCB(void);

int *
sceCdCallback(void (*func)(int))
{
	int *old;

	if (sceCdSync(1))
		return 0;
	old = (int *)sceCdCbfunc;
	if (DIntr()) {
		sceCdCbfunc = func;
		sceCdCb_Gp = GetGp();
		EIntr();
	} else {
		sceCdCbfunc = func;
		sceCdCb_Gp = GetGp();
	}
	return old;
}

/*
 * RPC end function: records the func number, and for stream completions
 * (func 11) just clears the flag and returns; every other command signals
 * the semaphores and wakes the callback thread.
 */
void
_sceCd_cd_callback(void *arg)
{
	sceCdCbfunc_num = *(int *)arg;
	sceCdCbfunc_number = sceCdCbfunc_num;
	if (sceCdCbfunc_num == CD_FUNC_STREAM) {
		sceCdCbfunc_num = 0;
		_sceCd_c_cb_sem = 0;
		return;
	}
	iSignalSema(_sceCd_ncmd_semid);
	if (cb_thid != 0 && sceCdCbfunc != 0) {
		iSignalSema(cb_semid);
	} else {
		_sceCd_c_cb_sem = 0;
	}
	sceCdCbfunc_num = 0;
}

/*
 * The callback thread: waits on cb_semid, calls the registered callback
 * with the recorded func number, on the library's $gp.
 */
void
_sceCd_cbLoop(void *arg)
{
	for (;;) {
		WaitSema(cb_semid);
		if (sceCdCbfunc_num == -1) {
			_sceCd_c_cb_sem = 0;
			sceCdCbfunc_num = 0;
			sceCdPoffCbfunc_num = 0;
			cb_thid = 0;
			ExitDeleteThread();
		}
		if (SCE_CD_debug > 0)
			scePrintf("sceCdCbfunc= %d sceCdCbfunc_num= %d\n",
			    sceCdCbfunc, sceCdCbfunc_number);
		if (sceCdCbfunc != 0 && sceCdCbfunc_number != 0) {
			void *gp_save;

			CD_GPSAVE(gp_save);
			CD_GPLOAD(sceCdCb_Gp);
			sceCdCbfunc(sceCdCbfunc_number);
			CD_GPSET(gp_save);
		}
		_sceCd_c_cb_sem = 0;
	}
}

int
sceCdInitEeCB(int cb_prio, void *stack_addr, int stack_size)
{
	if (cb_thid != 0) {
		ChangeThreadPriority(cb_thid, cb_prio);
		return 0;
	}
	CD_TPENTRY(cb_tp, _sceCd_cbLoop);
	CD_TPSTACK(cb_tp, stack_addr);
	CD_TPSIZE(cb_tp, stack_size);
	CD_TPGP(cb_tp, 0);
	CD_TPPRIO(cb_tp, cb_prio);
	CD_TPNAME(cb_tp, "SceCdCallbackThread");
	cb_thid = CreateThread((struct ThreadParam *)&cb_tp);
	StartThread(cb_thid, NULL);
	return 1;
}

/*
 * RPC end function for reads: the read-complete record in
 * _sceCd_rd_intr_data carries up to two unaligned chunks {size, dest,
 * data[64]}; copies them to the user's buffers (both cached and through
 * the 0x20000000 alias, like the original), then records the completion.
 */
void
_sceCd_cd_read_intr(void *data)
{
	volatile int *r = (volatile int *)(0x20000000 | (uintptr_t)data);
	int i;

	if (r[0] > 0) {
		for (i = 0; i < r[0]; i++) {
			uint8_t c = ((uint8_t *)(r + 4))[i];
			*(uint8_t *)((uintptr_t)r[2] + i | 0x20000000) = c;
			*(uint8_t *)((uintptr_t)r[2] + i) = c;
		}
	}
	if (r[1] > 0) {
		for (i = 0; i < r[1]; i++) {
			uint8_t c = ((uint8_t *)(r + 20))[i];
			*(uint8_t *)((uintptr_t)r[3] + i | 0x20000000) = c;
			*(uint8_t *)((uintptr_t)r[3] + i) = c;
		}
	}
	_sceCd_cd_callback(&sceCdCbfunc_num);
}

/*
 * Create the three command semaphores (max 1, init 1) and the callback
 * semaphore (init 0, starts locked).
 */
static void
cmd_sem_init(void)
{
	if (_sceCd_ncmd_semid != -1 && _sceCd_scmd_semid != -1 &&
	    _sceCd_rcmd_semid != -1)
		return;
	{
		cd_semaparam sp;

		sp.maxCount = 1;
		sp.option = (uint32_t)"SceCdNcmdSema";
		sp.initCount = 1;
		_sceCd_ncmd_semid = CD_CREATESEMA(&sp);
		sp.option = (uint32_t)"SceCdScmdSema";
		_sceCd_scmd_semid = CD_CREATESEMA(&sp);
		sp.option = (uint32_t)"SceCdRcmdSema";
		_sceCd_rcmd_semid = CD_CREATESEMA(&sp);
		sp.option = (uint32_t)"SceCdCallbackSema";
		sp.initCount = 0;
		cb_semid = CD_CREATESEMA(&sp);
		_sceCd_c_cb_sem = 0;
	}
}

/*
 * Tear everything down: wake the callback thread with -1, delete the
 * semaphores, remove the power-off SIF handler.
 */
static void
cdvd_exit(void)
{
	int intr;

	if (cb_thid != 0) {
		sceCdCbfunc_num = -1;
		SignalSema(cb_semid);
	}
	DeleteSema(_sceCd_ncmd_semid);
	DeleteSema(_sceCd_scmd_semid);
	DeleteSema(_sceCd_rcmd_semid);
	DeleteSema(cb_semid);
	intr = DIntr();
	sceSifRemoveCmdHandler(CD_SIFCMD_POFF);
	if (intr)
		EIntr();
}

int *
sceCdPOffCallback(void (*func)(void *), void *addr)
{
	int *old;

	if (_icmd_bind < 0)
		PowerOffCB();
	old = (int *)sceCdPoffCbfunc;
	if (DIntr()) {
		sceCdPoffCbdata = addr;
		sceCdPoffCbfunc = func;
		sceCdCbPoff_Gp = GetGp();
		EIntr();
	} else {
		sceCdPoffCbdata = addr;
		sceCdPoffCbfunc = func;
		sceCdCbPoff_Gp = GetGp();
	}
	return old;
}

/* the power-off SIF handler */
static void
_sceCd_Poff_Intr(void *a, void *b)
{
	if (sceCdPoffCbfunc != 0 && Init_seq == 0) {
		void *gp_save;

		CD_GPSAVE(gp_save);
		CD_GPLOAD(sceCdCbPoff_Gp);
		sceCdPoffCbfunc(sceCdPoffCbdata);
		CD_GPSET(gp_save);
	}
}

/* install the power-off SIF handler */
static int
PowerOffCB(void)
{
	int intr;

	Init_seq = 1;
	intr = DIntr();
	sceSifAddCmdHandler(CD_SIFCMD_POFF, _sceCd_Poff_Intr, 0);
	if (intr)
		EIntr();
	Init_seq = 0;
	_icmd_bind = 1;
	return 1;
}

int
sceCdLayerSearchFile(sceCdlFILE *fp, const char *name, int layer)
{
	int i;

	cmd_sem_init();
	if (PollSema(_sceCd_ncmd_semid) != _sceCd_ncmd_semid)
		return 0;
	ncmd_sema_keep_cmd = 1;
	if (sceCdSync(1)) {
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	sceSifInitRpc(0);
	if (_sf_bind < 0) {
		for (;;) {
			if (sceSifBindRpc(&cdrdsf, CD_RPC_SEARCHFILE, 0) >= 0) {
				if (CD_SERVER(cdrdsf) != 0) {
					_sf_bind = 0;
					break;
				}
			} else if (SCE_CD_debug > 0) {
				scePrintf("Libcdvd bind err CdSearchFile\n");
			}
			cd_delay();
		}
	}
	_sf_data[36] = name[0];
	for (i = 1; i < 256; i++) {
		_sf_data[36 + i] = name[i];
		if (name[i] == '\0')
			break;
	}
	if (i == 256)
		_sf_data[36 + 255] = '\0';
	if (SCE_CD_debug > 0)
		scePrintf("ee call cmd search %s\n", &_sf_data[36]);
	*(uint32_t *)(_sf_data + 296) = layer;
	*(uint32_t *)(_sf_data + 292) = (uint32_t)_sf_data;
	sceSifWriteBackDCache(_sf_data, 300);
	if (sceSifCallRpc(&cdrdsf, 0, 0, _sf_data, 300, sfrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	memcpy(fp, (void *)(0x20000000 | (uintptr_t)_sf_data), 36);
	if (SCE_CD_debug > 0) {
		scePrintf("search name %s\n", fp->name);
		scePrintf("search size %d\n", fp->size);
		scePrintf("search loc lbn %d\n", fp->lsn);
	}
	i = *(int *)CD_UNCACHED(sfrdata);
	SignalSema(_sceCd_ncmd_semid);
	return i;
}

int
sceCdSearchFile(sceCdlFILE *fp, const char *name)
{
	return sceCdLayerSearchFile(fp, name, 0);
}

/*
 * Take the ncmd semaphore and wait for the previous command.  cmd is the
 * library's internal command index (3 readchain, 4 read, 5 readiopm,
 * 6 readdvdv, 7 cdda, 8 gettoc, 9 seek, 10 standby, 11 stop, 12 pause),
 * not the wire func number.
 */
int
_sceCd_ncmd_prechk(int cmd)
{
	cmd_sem_init();
	if (PollSema(_sceCd_ncmd_semid) != _sceCd_ncmd_semid) {
		if (SCE_CD_debug > 0)
			scePrintf("Ncmd fail sema cur_cmd:%d keep_cmd:%d\n",
			    cmd, ncmd_sema_keep_cmd);
		return 0;
	}
	ncmd_sema_keep_cmd = cmd;
	if (sceCdSync(1)) {
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	sceSifInitRpc(0);
	if (_ncmd_bind < 0) {
		for (;;) {
			if (sceSifBindRpc(&_sceCd_cd_ncmd, CD_RPC_NCMD, 0) >= 0) {
				if (CD_SERVER(_sceCd_cd_ncmd) != 0) {
					_ncmd_bind = 0;
					break;
				}
			} else if (SCE_CD_debug > 0) {
				scePrintf("Libcdvd bind err N CMD\n");
			}
			cd_delay();
		}
	}
	return 1;
}

int
sceCdNcmdDiskReady(void)
{
	int r;

	if (_sceCd_ncmd_prechk(2) == 0)
		return 0;
	if (sceSifCallRpc(&_sceCd_cd_ncmd, 14, 0, 0, 0,
	    _sceCd_ncmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_ncmd_semid);
		return 0;
	}
	r = *(int *)CD_UNCACHED(_sceCd_ncmdrdata);
	SignalSema(_sceCd_ncmd_semid);
	return r;
}

/* 2.4-era micro-sleep, exported for cdvd047/048's poll loops: the
 * kernel has no DelayThread yet at this vintage (that's a 3.0-era
 * thread.o addition), so libcdvd carries its own -- a one-shot
 * SetAlarm whose callback signals a throwaway semaphore.  The
 * callback runs in alarm (interrupt-disabled) context and re-enables
 * interrupts on its way out, the same sync/ei tail as filestub.c's
 * _sceFs_Poff_Intr.  Reversed from SDK 2.4.2's cdvd000.o. */
static void
CB_DelayTh(int id, uint16_t time, void *arg)
{
	(void)id;
	(void)time;
	iSignalSema((int)arg);
	__asm__ volatile("sync\n\tei" ::: "memory");
}

int
sceCdDelayThread(unsigned int usec)
{
	struct SemaParam sp;
	int sid;

	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	sid = CreateSema(&sp);
	SetAlarm(usec & 0xffff, CB_DelayTh, (void *)sid);
	WaitSema(sid);
	return DeleteSema(sid);
}

int
sceCdSync(int mode)
{
	if (mode == 0) {
		if (SCE_CD_debug > 0)
			scePrintf("N cmd wait\n");
		while (_sceCd_c_cb_sem != 0 ||
		    CD_CHECKSTAT(&_sceCd_cd_ncmd) != 0)
			sceCdDelayThread(4000);
		return 0;
	}
	if (_sceCd_c_cb_sem != 0)
		return 1;
	if (CD_CHECKSTAT(&_sceCd_cd_ncmd) != 0)
		return 1;
	return 0;
}

int
sceCdSyncS(int mode)
{
	if (mode == 0) {
		if (SCE_CD_debug > 0)
			scePrintf("S cmd wait\n");
		while (CD_CHECKSTAT(&_sceCd_cd_scmd) != 0)
			sceCdDelayThread(4000);
		return 0;
	}
	return CD_CHECKSTAT(&_sceCd_cd_scmd);
}

/* the scmd twin of _sceCd_ncmd_prechk */
int
_sceCd_scmd_prechk(int cmd)
{
	cmd_sem_init();
	if (PollSema(_sceCd_scmd_semid) != _sceCd_scmd_semid) {
		if (SCE_CD_debug > 0)
			scePrintf("Scmd fail sema cur_cmd:%d keep_cmd:%d\n",
			    cmd, scmd_sema_keep_cmd);
		return 0;
	}
	scmd_sema_keep_cmd = cmd;
	if (sceCdSyncS(1)) {
		SignalSema(_sceCd_scmd_semid);
		return 0;
	}
	sceSifInitRpc(0);
	if (_scmd_bind < 0) {
		for (;;) {
			if (sceSifBindRpc(&_sceCd_cd_scmd, CD_RPC_SCMD, 0) >= 0) {
				if (CD_SERVER(_sceCd_cd_scmd) != 0) {
					_scmd_bind = 0;
					break;
				}
			} else if (SCE_CD_debug > 0) {
				scePrintf("Libcdvd bind err S cmd\n");
			}
			cd_delay();
		}
	}
	return 1;
}

/*
 * The exported internals accessor, used by the ERX loader: returns the
 * ncmd/scmd semaphore ids and buffer addresses, always reports success.
 */
int
_sceCdSC(int cmd, int *out)
{
	int v0 = 0;

	if (cmd == 0x8001)
		v0 = _sceCd_ncmd_semid;
	else if (cmd == 0x8003)
		v0 = (int)_sceCd_ncmdrdata;
	else if (cmd == 0x8002)
		v0 = (int)_sceCd_ncmdsdata;
	else if (cmd == 0x8004)
		v0 = (int)&_sceCd_cd_ncmd;
	else if (cmd == 0x8011) {
		*out = _sceCd_scmd_semid;
		return 1;
	} else if (cmd == 0x8013)
		v0 = (int)_sceCd_scmdrdata;
	else if (cmd == 0x8012)
		v0 = (int)_sceCd_scmdsdata;
	else if (cmd == 0x8014)
		v0 = (int)&_sceCd_cd_scmd;
	*out = v0;
	return 1;
}

int
sceCdInit(int init_mode)
{
	int ret;
	int intr;
	int verb, ver1, ver2;
	int s0 = 1;

	if (sceCdSyncS(1))
		return 0;
	sceSifInitRpc(0);
	Init_seq = 1;
	c_cnt++;
	_it_bind = -1;
	_icmd_bind = -1;
	_sf_bind = -1;
	_ncmd_bind = -1;
	_scmd_bind = -1;
	_scmd_dr_bind = -1;
	_sceCd_ee_read_mode = 0;
	for (;;) {
		ret = sceSifBindRpc(&cdit, CD_RPC_INIT, 0);
		if (ret >= 0 && CD_SERVER(cdit) != 0) {
			_i_mode = init_mode;
			_it_bind = 0;
			sceSifWriteBackDCache(&_i_mode, 4);
			if (sceSifCallRpc(&cdit, 0, 0, &_i_mode, 4,
			    _sceCd_scmdrdata, 16, 0, 0) < 0) {
				Init_seq = 0;
				return 0;
			}
			break;
		}
		if (ret < 0 && SCE_CD_debug > 0)
			scePrintf("Libcdvd bind err %d CD_Init %d\n", ret, c_cnt);
		cd_delay();
	}
	verb = *(int *)CD_UNCACHED(&_sceCd_scmdrdata[12]);
	ver1 = *(int *)CD_UNCACHED(&_sceCd_scmdrdata[4]);
	ver2 = *(int *)CD_UNCACHED(&_sceCd_scmdrdata[8]);
	if (verb == 0xff) {
		/* nothing at all */
	} else if (verb == 0xfe) {
		SCE_CD_debug = 1;
	} else if (ver1 / 256 < 2) {
		s0 = 2;
	} else if (ver2 / 256 < 2) {
		s0 = 2;
	}
	Init_seq = 0;
	if (init_mode == SCECdEXIT) {
		if (SCE_CD_debug > 0)
			scePrintf("Libcdvd Exit\n");
		cdvd_exit();
		_sceCd_ncmd_semid = -1;
		_sceCd_scmd_semid = -1;
		cb_semid = -1;
		_sceCd_CdInit_ON = 0;
	} else {
		cmd_sem_init();
		PowerOffCB();
		_sceCd_CdInit_ON = 1;
	}
	return s0;
}

/*
 * The old diskready path: the SCMD server's DiskReady function.
 */
int
sceCdDiskReady_old(int mode)
{
	int intr;
	int r;

	if (SCE_CD_debug > 0)
		scePrintf("OLD DiskReady Call\n");
	intr = DIntr();
	_sceCd_old_module = 1;
	if (intr)
		EIntr();
	cmd_sem_init();
	if (PollSema(_sceCd_scmd_semid) != _sceCd_scmd_semid)
		return SCECdNotReady;
	if (sceCdSyncS(1)) {
		SignalSema(_sceCd_scmd_semid);
		return mode == 8 ? -1 : SCECdNotReady;
	}
	sceSifInitRpc(0);
	if (_scmd_dr_bind < 0) {
		for (;;) {
			if (sceSifBindRpc(&cddr, CD_RPC_DR_SCMD, 0) >= 0) {
				if (CD_SERVER(cddr) != 0) {
					_scmd_dr_bind = 0;
					break;
				}
			} else if (SCE_CD_debug > 0) {
				scePrintf("Libcdvd bind err CdDiskReady\n");
			}
			cd_delay();
		}
	}
	_dr_mode = mode;
	sceSifWriteBackDCache(&_dr_mode, 4);
	if (sceSifCallRpc(&cddr, 0, 0, &_dr_mode, 4,
	    _sceCd_scmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_scmd_semid);
		return mode == 8 ? -1 : SCECdNotReady;
	}
	if (SCE_CD_debug > 0)
		scePrintf("DiskReady ended\n");
	r = *(int *)CD_UNCACHED(_sceCd_scmdrdata);
	SignalSema(_sceCd_scmd_semid);
	return r;
}

/*
 * The new diskready path: the RCMD server's DiskReady, with the old scmd
 * path as fallback when the rcmd server is not present.
 */
int
sceCdDiskReady(int mode)
{
	int intr;
	int r;

	if (SCE_CD_debug > 0)
		scePrintf("NEW DiskReady Call\n");
	cmd_sem_init();
	if (PollSema(_sceCd_rcmd_semid) != _sceCd_rcmd_semid)
		return mode == 8 ? -1 : SCECdNotReady;
	sceSifInitRpc(0);
	if (_scmd_dr_bind < 0) {
		int tries = 0;

		for (;;) {
			if (sceSifBindRpc(&cddr, CD_RPC_DR_RCMD, 0) < 0) {
				if (SCE_CD_debug > 0)
					scePrintf("Libcdvd bind err CdDiskReady\n");
				cd_delay();
				continue;
			}
			if (CD_SERVER(cddr) != 0) {
				_scmd_dr_bind = 0;
				break;
			}
			/* bound but the server pointer is not set yet: the IOP
			 * fills it in asynchronously, so retry up to 17 times */
			if (tries >= 17) {
				SignalSema(_sceCd_rcmd_semid);
				return sceCdDiskReady_old(mode);
			}
			cd_delay();
			tries++;
		}
	}
	intr = DIntr();
	_sceCd_old_module = 0;
	if (intr)
		EIntr();
	_dr_mode = mode;
	sceSifWriteBackDCache(&_dr_mode, 4);
	if (sceSifCallRpc(&cddr, 0, 0, &_dr_mode, 4,
	    _sceCd_rcmdrdata, 4, 0, 0) < 0) {
		SignalSema(_sceCd_rcmd_semid);
		return mode == 8 ? -1 : SCECdNotReady;
	}
	if (SCE_CD_debug > 0)
		scePrintf("DiskReady ended\n");
	r = *(int *)CD_UNCACHED(_sceCd_rcmdrdata);
	SignalSema(_sceCd_rcmd_semid);
	return r;
}
