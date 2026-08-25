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
 * `ei`) at 2.0, replacing 1.0's eestub.c doing the di/ei *around* the
 * call instead of inside it.
 *
 * Reversed from DTL-S12010 libkernl.a(filestub.o); built with
 * 2.9-ee-990721 (make kernl-check checks this file against the 2.0
 * reference, so it no longer scores 100% now that the file has moved
 * on to 2.4 content below -- same accepted state as iopheap.c/
 * eeloadfile.c/iopreset.c).
 *
 * 2.4 diff-forward (IN PROGRESS, large member, landed partial): 12
 * functions -> 39, ~1750 -> ~3500 .text instructions, several whole
 * new subsystems.  Verified against the real 2.4 filestub.o via
 * memberdiff.py + KERNL_CC=<2.96-ee-001003-1> -fno-optimize-sibling-
 * calls (this compiler sibcalls simple "return f(x);" wrappers by
 * default at -O2, which the real object's small dispatch wrappers do
 * NOT do -- the flag makes memberdiff builds match; without it every
 * _sceCallCode-backed wrapper below false-diffs as non-exact).
 *
 * Landed this pass, .data section fully byte-exact (156B, was 16B):
 *  - A new semaphore layer: _sceFsIobSemaMK lazily creates
 *    _fs_iob_semid/_fs_fsq_semid (one CreateSema call, struct reused
 *    for both, maxCount=1/initCount=1); _sceFsSemInit/_sceFsWaitS/
 *    _sceFsSigSema do the same for the single general-purpose
 *    _fs_semid mutex.  Logic and .data offsets confirmed exact;
 *    instruction-level register scheduling (frame size, where `sd
 *    ra` lands) is a residual, accepted after the usual two honest
 *    restructuring attempts didn't move it (see LIBKERNL-PLAN.md).
 *  - _sceCallCode: new shared "path + fno" RPC helper backing the
 *    five thin wrappers below (sceRemove/sceRmdir/sceDelDrv/
 *    sceChdir/sceUmount, all confirmed functionally exact modulo the
 *    known jal-target address-0 relocation-mislabeling false
 *    positive, plus a last-in-file missing-pad-nop artifact on
 *    sceUmount that will self-resolve once more functions follow
 *    it).  Wraps the whole call in the _fs_semid mutex but releases
 *    it right after the RPC returns, before waiting on a fresh
 *    per-call completion semaphore (maxCount=1/initCount=0) -- other
 *    callers aren't blocked on this one's IOP round trip.
 *  - new_iob/get_iob: di/ei bracket replaced by the _fs_iob_semid
 *    mutex, same shape as the DIntr/EIntr migrations elsewhere in
 *    libkernl this pass, just semaphore- instead of interrupt-based.
 *    _iob itself grew 16 -> 32 entries (confirmed via the object's
 *    .bss spacing, still 16B each).
 *  - sceFsInit: registers two new SIF cmd handlers
 *    (_sceFs_Rcv_Intr/_sceFs_Poff_Intr, fnos 0x80000011/0x80000013)
 *    under a DIntr/EIntr bracket, then the fno=0xff version-handshake
 *    RPC grows an 8-byte payload (was 0) handing the IOP both halves
 *    of the new double-buffered _rcv_data_cmd area; the reply's
 *    second word (double-buffering wanted) lands in the new
 *    _fs_rcv_bufdbl.  High-level logic reversed and believed
 *    correct; not yet byte-exact (115/124 instructions, real
 *    register-allocation delta, not just scheduling).
 *
 * NOT YET DONE (tracked in LIBKERNL-PLAN.md, not guessed at here):
 *  - _sceFs_Rcv_Intr (900B) and _sceFs_Poff_Intr (44B) are empty
 *    placeholder bodies only, so the tree keeps linking -- their real
 *    logic (the async I/O completion callbacks _sceCallCode/sceFsInit
 *    already assume exist) is unreversed.
 *  - scePowerOffHandler is entirely unwritten.
 *  - sceOpen/sceClose/sceLseek/sceRead/sceWrite/sceIoctl are still
 *    their 2.0 bodies verbatim (down to still using the 2.0-only
 *    _rcv_data/_intr_data buffers kept at the end of the statics
 *    block for them) -- not migrated to the semaphore/double-buffer
 *    scheme sceFsInit above now expects.
 *  - 15 more brand-new functions (sceMkdir, sceFormat, sceAddDrv,
 *    sceDopen, sceDclose, sceDread, sceGetstat, sceChstat, sceRename,
 *    sceSync, sceMount, sceLseek64, sceDevctl, sceSymlink,
 *    sceReadlink, sceIoctl2) are entirely unwritten; all already have
 *    real signatures in sifdev.h.
 *  - .rodata (109B, presumably format-ish strings or a jump/dispatch
 *    table for the many new functions) and the remaining .bss
 *    layout are consequently still unresolved.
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
extern void sceSifAddCmdHandler(u_int, void (*)(void *, void *), void *);
extern int   memcmp(const void *, const void *, u_int);
extern void *memcpy(void *, const void *, u_int);
extern void *memset(void *, int, u_int);

extern char __ps2_klibinfo__[];

/* New at 2.4, global (SCE's real name from the object's retained local
 * symbol table -- the ONLY non-static datum in this member): a 128B
 * .data structure at offset 0, layout not yet reversed (needs
 * _sceFs_Rcv_Intr, not done yet -- see LIBKERNL-PLAN.md). Sized as an
 * opaque byte array for now so every static declared after it lands
 * at its correct real .data offset. */
u_char _sceFs_q[128] = {0};
/* "return buffer selector" -- toggles which half of _rcv_data_cmd's
 * double buffer is live; read/written where the two halves are
 * actually used, not yet reversed. */
static u_int ee_retbuf_sel = 0;	/* .data+0x80 */
static int _fs_init = 0;		/* .data+0x84 */
static u_int _fs_rcv_bufdbl = 0;	/* .data+0x88, sceFsInit's own name */
static int _fs_semid = -1;		/* .data+0x8c */
static int _fs_iob_semid = -1;		/* .data+0x90 */
static int _fs_fsq_semid = -1;		/* .data+0x94 */
static u_int _fswildcard = 0;		/* .data+0x98, purpose not yet reversed */

/* 3136B at 2.4 (grown from 2.0's 1028): confirmed via the object's own
 * .bss layout -- _rcv_data_rpc sits right after it at offset 0xc80.
 * The extra room backs _sceCallCode's bigger path-plus-header request
 * (path now starts at offset 12, not 4) and other new callers not yet
 * reversed here. */
static u_char _send_data[3136];
/* New at 2.4: _sceCallCode's own RPC reply slot. 64B despite only 4
 * being used, aligned(64) -- same idiom as _rcv_data/rdata elsewhere
 * in this member/library. */
static u_int _rcv_data_rpc[16] __attribute__((aligned(64)));
/* New at 2.4: a 2176B double-buffered async I/O data area -- sceFsInit
 * hands the IOP both halves' addresses (1088B each) in one shot via
 * its fno=0xff RPC payload. Interior layout not yet reversed (needs
 * _sceFs_Rcv_Intr). */
static u_char _rcv_data_cmd[2176] __attribute__((aligned(64)));
/* 32 entries at 2.4, up from 2.0's 16 -- confirmed via the object's
 * .bss layout (_iob spans exactly 512B = 32 * sizeof(struct Iob)
 * before _cd). */
static struct Iob _iob[32];
static struct SifClient _cd;
static u_char _fsversion[4];
/* New at 2.4: per-handler context blocks registered with
 * sceSifAddCmdHandler for the new _sceFs_Rcv_Intr/_sceFs_Poff_Intr
 * callbacks (fnos 0x80000011/0x80000013). 64B each, matching the
 * object's .bss spacing; interior layout not yet reversed. */
static u_char _sif_FsRcv_Data[64] __attribute__((aligned(64)));
static u_char _sif_FsPoff_Data[64] __attribute__((aligned(64)));

/* 2.0-vintage buffers, still used by the not-yet-migrated
 * sceOpen/Close/Lseek/Read/Write/Ioctl below. The real 2.4 object has
 * no such symbols at all (folded into _rcv_data_rpc/_rcv_data_cmd
 * above) -- kept here, past every real 2.4 .bss offset this pass has
 * pinned down, until those functions are migrated too. */
static u_int _rcv_data[4] __attribute__((aligned(64)));
static u_char _intr_data[144] __attribute__((aligned(64)));

/* New at 2.4: lazily creates the two iob/fsq semaphores together, both
 * maxCount=1/initCount=1 (a plain mutex shape), guarded on
 * _fs_iob_semid alone -- confirmed via the object: the same SemaParam
 * is passed to both CreateSema calls without being re-initialized
 * between them. */
static void
_sceFsIobSemaMK(void)
{
	struct SemaParam sp;

	if (_fs_iob_semid != -1)
		return;
	sp.maxCount = 1;
	sp.initCount = 1;
	sp.option = 0;
	_fs_iob_semid = CreateSema(&sp);
	_fs_fsq_semid = CreateSema(&sp);
}

/* New at 2.4: same lazy-create shape as _sceFsIobSemaMK, for the
 * single general-purpose _fs_semid mutex used by _sceCallCode. */
static void
_sceFsSemInit(void)
{
	struct SemaParam sp;

	if (_fs_semid != -1)
		return;
	sp.maxCount = 1;
	sp.initCount = 1;
	sp.option = 0;
	_fs_semid = CreateSema(&sp);
}

static void
_sceFsWaitS(void)
{
	_sceFsSemInit();
	WaitSema(_fs_semid);
}

static void
_sceFsSigSema(void)
{
	SignalSema(_fs_semid);
}

/* New at 2.4: the shared no-payload "path + fno" RPC helper -- backs
 * sceRemove/sceRmdir/sceDelDrv/sceChdir/sceUmount below.  Confirmed
 * via the object: the request buffer is fno-independent -- [0..3]=a
 * fresh per-call completion semaphore id (maxCount=1/initCount=0, so
 * it starts locked), [4..7]=pointer to a local reply word on this
 * function's own stack, [8..11]=4 (the reply size), [12...]=NUL-
 * terminated path (cap 1023 bytes + NUL, same truncation shape as
 * sceOpen's path copy).  Wraps the call in the general _fs_semid
 * mutex, but releases it right after the RPC call returns -- before
 * waiting on the per-call completion semaphore -- so other
 * _sceCallCode callers aren't blocked on this one's IOP round trip.
 * The 0x20000000-or'd read of _rcv_data_rpc[0] is the same
 * SPR-uncached-read idiom fs_read_intr already used at 2.0: it polls
 * whether the completion interrupt has already landed before
 * committing to WaitSema.  Returns -11 on an outright RPC call
 * failure either way. */
static int
_sceCallCode(const char *path, int fno)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;

	_sceFsWaitS();
	if (_fs_init == 0)
		sceFsInit();
	i = 0;
	_send_data[12] = path[0];
	if (path[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[12 + i] = path[i];
		} while (path[i] != 0);
	}
	if (i == 1024) {
		i = 1023;
		_send_data[1035] = 0;
	}
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, fno, 0, _send_data, i + 13, _rcv_data_rpc, 4, 0, 0);
	if (r < 0) {
		DeleteSema(id);
		_sceFsSigSema();
		return -11;
	}
	_sceFsSigSema();
	if (*(volatile int *)(0x20000000 | (u_int)_rcv_data_rpc) != 0) {
		WaitSema(id);
		DeleteSema(id);
		return reply;
	}
	DeleteSema(id);
	return -11;
}

/* di/sync.p bracket replaced by the new _fs_iob_semid mutex -- same
 * migration shape as the DIntr/EIntr swaps elsewhere in libkernl this
 * pass, just semaphore-based instead of interrupt-based.  Loop bound
 * grew 16 -> 32 along with _iob. */
static struct Iob *
new_iob(void)
{
	struct Iob *p;

	_sceFsIobSemaMK();
	WaitSema(_fs_iob_semid);
	for (p = _iob; p < _iob + 32; p++) {
		if (p->flag == 0) {
			p->flag = 0x10000000;
			SignalSema(_fs_iob_semid);
			return p;
		}
	}
	SignalSema(_fs_iob_semid);
	return 0;
}

static struct Iob *
get_iob(int fd)
{
	struct Iob *p;

	_sceFsIobSemaMK();
	WaitSema(_fs_iob_semid);
	if ((u_int)fd >= 32) {
		SignalSema(_fs_iob_semid);
		return 0;
	}
	p = &_iob[fd];
	SignalSema(_fs_iob_semid);
	return p;
}

static int
_fs_version(void)
{
	return memcmp(_fsversion, __ps2_klibinfo__ + 12, 4);
}

int
sceFsReset(void)
{
	_fs_init = 0;
	memset(_fsversion, 0, 4);
	return 0;
}

static void _sceFs_Rcv_Intr(void *, void *);
static void _sceFs_Poff_Intr(void *, void *);

/* New at 2.4: registers the two new SIF cmd handlers
 * (_sceFs_Rcv_Intr/_sceFs_Poff_Intr, fnos 0x80000011/0x80000013)
 * under a DIntr/EIntr bracket, then hands the IOP both halves of the
 * new double-buffered _rcv_data_cmd area (1088B each) via the
 * fno=0xff RPC's now-8-byte payload -- 2.0's version handshake sent
 * no payload at all.  rcv_adr is a function-local static (SCE's own
 * name, recovered from the object's retained local symbol table,
 * disambiguated there as "rcv_adr.30").  The RPC reply's second word
 * (whether the IOP wants double buffering) lands in _fs_rcv_bufdbl;
 * its first word (the version, same 4 bytes 2.0 compared) lands in
 * _fsversion via an uncached read instead of 2.0's memcpy. */
int
sceFsInit(void)
{
	static struct {
		u_int lo, hi;
	} rcv_adr;
	int r, en;
	struct Iob *p;

	sceSifInitRpc(0);
	*(u_int *)&_sif_FsPoff_Data[0] = 0;
	en = DIntr();
	*(u_int *)&_sif_FsPoff_Data[4] = 0;
	sceSifAddCmdHandler(0x80000011, _sceFs_Rcv_Intr, _sif_FsRcv_Data);
	sceSifAddCmdHandler(0x80000013, _sceFs_Poff_Intr, _sif_FsPoff_Data);
	if (en)
		EIntr();
	goto l_bind;
l_delay:
	r = 0x100000;
	do {
		r--;
	} while (r != -1);
l_bind:
	r = sceSifBindRpc(&_cd, 0x80000001, 0);
	if (r < 0)
		return -1;
	if (_cd.server == 0)
		goto l_delay;
	_sceFsIobSemaMK();
	WaitSema(_fs_iob_semid);
	for (p = _iob; p < _iob + 32; p++)
		p->flag = 0;
	SignalSema(_fs_iob_semid);
	rcv_adr.lo = (u_int)_rcv_data_cmd;
	rcv_adr.hi = (u_int)_rcv_data_cmd + 1088;
	r = sceSifCallRpc(&_cd, 0xff, 0, &rcv_adr, 8, _rcv_data_rpc, 8, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	*(u_int *)_fsversion =
	    *(volatile u_int *)(0x20000000 | (u_int)_rcv_data_rpc);
	_fs_init = 1;
	_fs_rcv_bufdbl =
	    *(volatile u_int *)(0x20000000 | (u_int)&_rcv_data_rpc[1]) == 2;
	return 0;
}

/* Placeholder bodies -- not yet reversed (900B/44B respectively in
 * the real object; see LIBKERNL-PLAN.md).  Empty rather than left
 * undefined so the tree keeps linking; sceRead/sceWrite/sceIoctl
 * still run through the old fs_read_intr path below until they're
 * migrated to these too. */
static void
_sceFs_Rcv_Intr(void *a, void *b)
{
}

static void
_sceFs_Poff_Intr(void *a, void *b)
{
}

int
sceOpen(const char *path, int flag)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob;
	int r, i;

	if (_fs_init == 0)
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

	if (_fs_init == 0)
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

	if (_fs_init == 0)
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

	if (_fs_init == 0)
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

	if (_fs_init == 0)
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

	if (_fs_init == 0)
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

/* New at 2.4, thin _sceCallCode wrappers (fnos confirmed via the
 * object): sceRemove=6, sceRmdir=8, sceDelDrv=16, sceChdir=18,
 * sceUmount=21. */
int
sceRemove(const char *filename)
{
	return _sceCallCode(filename, 6);
}

int
sceRmdir(const char *dirname)
{
	return _sceCallCode(dirname, 8);
}

int
sceDelDrv(const char *name)
{
	return _sceCallCode(name, 16);
}

int
sceChdir(const char *name)
{
	return _sceCallCode(name, 18);
}

int
sceUmount(const char *name)
{
	return _sceCallCode(name, 21);
}
