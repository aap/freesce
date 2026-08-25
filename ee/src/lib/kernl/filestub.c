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
 *  - sceClose/sceLseek/sceOpen migrated to the same semaphore/
 *    completion-sema scheme _sceCallCode established, each with its
 *    own request-payload shift (path/fd/index fields move from
 *    offset 4 to 12+): sceClose (fno 1) EXACT logic, only a register-
 *    scheduling residual (96/96 instructions). sceLseek (fno 4) adds
 *    a real new piece: an SCE_NOWAIT (iob->flag&0x8000) request is
 *    registered into the new 32-slot _sceFs_q async-completion queue
 *    (own _fs_fsq_semid lock) instead of being waited on, returning 0
 *    immediately (140/142 instructions). sceOpen (fno 0) gains an
 *    optional 3rd `mode` arg (sifdev.h updated to `...`) and masks
 *    the wire flag with 0x6fffffff, not 2.0's 0x0fffffff (confirmed
 *    from the object's mask constant); iob->flag/fd updates after the
 *    RPC move under the separate _fs_iob_semid lock, not the general
 *    one already released by then.  sceOpen's own residual (170/162
 *    instructions) is NOT just scheduling: this compiler's `...`
 *    prologue spills 6 GPRs + 4 FPRs, but the reference spills only
 *    6 GPRs (and reads back just one) -- tried plain fixed-arity and
 *    K&R-style definitions too, neither reproduces the GPR-only
 *    shape, so kept the ISO `...`+va_arg form (behaviorally correct,
 *    matches the one register the reference actually reads) and
 *    accepted the residual.
 *  - Found _sceFs_q's real shape (32 x -1 int array, guarded by
 *    _fs_fsq_semid) and _fswildcard's real type (a `const char *`
 *    into .rodata, same "...." string as eeloadfile.o's _lf_wild --
 *    confirmed via .rel.data, not guessed) while landing sceLseek;
 *    both were placeholder/wrong-typed statics before this pass.
 *  - sceRead (fno 2) migrated too: same shape as sceWrite/sceLseek,
 *    plus a genuinely new unconditional
 *    sceSifWriteBackDCache(_send_data, 32) flushing the request
 *    itself before the RPC call (2.0 never did this).  No callback
 *    pointer is passed to sceSifCallRpc any more -- 2.0's
 *    fs_read_intr + its _intr_data argument are both gone, replaced
 *    by _sceFs_Rcv_Intr below (registered once, globally, in
 *    sceFsInit).  158/152 instructions, scheduling residual only.
 *  - _sceFs_Rcv_Intr partially landed: confirmed structure (buffer-
 *    half selection via ee_retbuf_sel, a 16B generic header + memcpy,
 *    a 25-way switch on a completion-shape selector recovered from
 *    the .rodata jump table, and a tail keyed on the header result's
 *    SIGN -- non-negative is a semaphore id to iSignalSema()
 *    directly, negative is a NOWAIT completion needing a _sceFs_q
 *    scan-and-clear instead) and one confirmed switch case: selector
 *    2 (== sceRead's fno) reproduces 2.0's fs_read_intr exactly, just
 *    at every offset +20.  The other 4 distinct targets the jump
 *    table names (selectors 11, 12, 23/25/26) fall through to a
 *    no-op `default`, same as every genuinely-unhandled selector --
 *    safe for now since nothing that would need them (sceGetstat,
 *    sceReadlink, etc.) is written yet, but real content, not
 *    scheduling: 90/226 instructions.  See LIBKERNL-PLAN.md's
 *    "_sceFs_Rcv_Intr structural findings" for what each of those 4
 *    targets is suspected (not confirmed) to be.
 *
 * NOT YET DONE (tracked in LIBKERNL-PLAN.md, not guessed at here):
 *  - _sceFs_Rcv_Intr's 4 remaining switch cases (selectors 11, 12,
 *    23, 25, 26 -- see above) and _sceFs_Poff_Intr (44B, still an
 *    empty placeholder body).
 *  - scePowerOffHandler is entirely unwritten.
 *  - sceIoctl is still its 2.0 body verbatim (down to still using the
 *    2.0-only _rcv_data buffer kept at the end of the statics block
 *    for it) -- not migrated.  Partial disassembly already found real
 *    new cmd handling beyond a payload reshuffle (cmd==2 reads a size
 *    out of the double-buffer via ee_retbuf_sel; sceSifCheckStatRpc
 *    is gone, replaced by direct inline data inspection whose shape
 *    isn't understood yet). sceIoctl is also one of the 5 functions
 *    (along with _sceFs_Rcv_Intr/scePowerOffHandler, already noted
 *    above) where the 2.4.2 reference disc (see ps2-sdk-242-disc-
 *    found memory note) differs in size from the /usr/local/sce_24
 *    reference this file has been built against -- worth a direct
 *    2.4.2 comparison when reversing it.
 *  - 15 more brand-new functions (sceMkdir, sceFormat, sceAddDrv,
 *    sceDopen, sceDclose, sceDread, sceGetstat, sceChstat, sceRename,
 *    sceSync, sceMount, sceLseek64, sceDevctl, sceSymlink,
 *    sceReadlink, sceIoctl2) are entirely unwritten; all already have
 *    real signatures in sifdev.h.
 *  - .rodata's 104B jump table is now understood (backs
 *    _sceFs_Rcv_Intr's switch, see above) but the table's own bytes
 *    aren't emitted by this file yet (no C construct here reliably
 *    produces the identical table), so .rodata itself is still not
 *    byte-exact.
 */
#include <stdarg.h>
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
 * symbol table -- the ONLY non-static datum in this member): a
 * 32-entry async-completion queue, guarded by _fs_fsq_semid.  Every
 * slot inits to -1 (confirmed via the object's raw .data bytes, not
 * guessed); a slot holding a semaphore id means "this NOWAIT request
 * hasn't been reaped yet".  sceLseek is the first reversed function
 * to touch it -- reap/consumer side not yet found. */
u_int _sceFs_q[32] = {
	-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
	-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
};
/* "return buffer selector" -- toggles which half of _rcv_data_cmd's
 * double buffer is live; read/written where the two halves are
 * actually used, not yet reversed. */
static u_int ee_retbuf_sel = 0;	/* .data+0x80 */
static int _fs_init = 0;		/* .data+0x84 */
static u_int _fs_rcv_bufdbl = 0;	/* .data+0x88, sceFsInit's own name */
static int _fs_semid = -1;		/* .data+0x8c */
static int _fs_iob_semid = -1;		/* .data+0x90 */
static int _fs_fsq_semid = -1;		/* .data+0x94 */
/* A `const char *` pointer into .rodata (confirmed via the object's
 * .rel.data: R_MIPS_32 .rodata at this offset, exact same shape as
 * eeloadfile.o's _lf_wild), not a plain flag -- points at the same
 * "...." wildcard string this session already found there. */
static const char *_fswildcard = "....";	/* .data+0x98 */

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

/* 2.0-vintage buffer, still used by the not-yet-migrated sceIoctl
 * below. The real 2.4 object has no such symbol at all (folded into
 * _rcv_data_rpc/_rcv_data_cmd above) -- kept here, past every real
 * 2.4 .bss offset this pass has pinned down, until sceIoctl is
 * migrated too. (_intr_data, 2.0's other leftover buffer, is gone --
 * it was only ever used by fs_read_intr, itself gone now that
 * sceRead's real completion handling moved to _sceFs_Rcv_Intr.) */
static u_int _rcv_data[4] __attribute__((aligned(64)));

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

/* New at 2.4: the shared SIF cmd handler (fno 0x80000011) for every
 * async filestub RPC's actual completion -- registered once in
 * sceFsInit, not per-call (2.0's fs_read_intr + its own _intr_data
 * argument, passed fresh to every sceSifCallRpc, is gone).  `pkt` is
 * the incoming SIF packet; its word at offset 12 (only read when
 * _fs_rcv_bufdbl is set) selects which 1088B half of the new
 * double-buffered _rcv_data_cmd this completion landed in -- recorded
 * in ee_retbuf_sel (confirmed via the object, resolving that
 * static's real purpose).
 *
 * The selected half's first 16 bytes are a generic header:
 * [0]=result (see below), [4]=a completion-shape selector,
 * [8]=dest pointer, [12]=length -- if result>=0, a plain
 * memcpy(dest, half+16, length) always runs first, then a 25-way
 * switch on selector-2 (recovered from .rodata's jump table) does
 * any shape-specific extra work.  Only one shape is confirmed so far:
 * selector 2 (== sceRead's fno) reproduces 2.0's fs_read_intr
 * *exactly*, just at every offset +20 (two more length/dest pairs at
 * half+20/24/28/32, two more source regions at half+36/100) -- every
 * other selector value in the table falls straight through with no
 * extra work, which is also what an unhandled/not-yet-reversed
 * selector safely does here (see LIBKERNL-PLAN.md for the ones still
 * open: 11, 12, 23, 25, 26).
 *
 * `result`'s SIGN is the real completion-routing bit, confirmed from
 * the object, not the switch selector: a non-negative result IS the
 * semaphore id to iSignalSema() directly (the synchronous-wait
 * shape). A negative result is -id for a NOWAIT request that was
 * registered into _sceFs_q (see sceRead/Write/Lseek's own landing
 * comments) -- this handler finds the matching slot and frees it
 * (sets it back to -1) instead of signaling anything, since a NOWAIT
 * caller already returned 0 without waiting. */
static void
_sceFs_Rcv_Intr(void *pkt, void *harg)
{
	int sel = _fs_rcv_bufdbl ? ((u_int *)pkt)[3] : 0;
	volatile u_int *buf;
	int result, cmd, len, i;
	void *dest;

	ee_retbuf_sel = sel;
	buf = (volatile u_int *)(0x20000000 | ((u_int)_rcv_data_cmd + sel * 1088));
	result = buf[0];
	cmd = buf[1];
	dest = (void *)buf[2];
	len = buf[3];
	if (result >= 0)
		memcpy(dest, (void *)(buf + 4), len);
	switch (cmd - 2) {
	case 0: {
		int len1 = buf[5];
		int len2 = buf[6];
		u_char *dest1 = (u_char *)buf[7];
		u_char *dest2 = (u_char *)buf[8];
		u_char *src1 = (u_char *)(buf + 9);
		u_char *src2 = (u_char *)buf + 100;

		if (len1 > 0)
			for (i = 0; i < len1; i++)
				dest1[i] = src1[i];
		if (len2 > 0)
			for (i = 0; i < len2; i++)
				dest2[i] = src2[i];
		break;
	}
	default:
		break;
	}
	if (result < 0) {
		int neg = -result;

		if (_sceFs_q[0] == neg) {
			_sceFs_q[0] = -1;
			return;
		}
		for (i = 1; i < 32; i++) {
			if (_sceFs_q[i] == neg) {
				_sceFs_q[i] = -1;
				return;
			}
		}
		return;
	}
	iSignalSema(result);
}

static void
_sceFs_Poff_Intr(void *a, void *b)
{
}

/* Migrated to the semaphore/completion-sema scheme; also gains an
 * optional 3rd (mode) arg -- see sifdev.h's declaration comment.
 * Request payload grows to [12..15]=flag&0x6fffffff (was &0x0fffffff
 * -- 2.4 keeps bits 0x60000000, confirmed from the object's mask
 * constant, not guessed), [16..19]=mode, [20...]=path (cap still
 * 1023B+NUL), then a trailing [+0]=iob index word right after the
 * path buffer.  iob->flag/iob->fd updates after the RPC returns are
 * under a SEPARATE _fs_iob_semid lock (not the general _fs_semid,
 * already released by then) -- same lock new_iob/get_iob use, since
 * this is really an iob-table write, not part of the RPC-call
 * critical section. */
int
sceOpen(const char *path, int flag, ...)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob;
	struct SemaParam sp;
	va_list ap;
	int mode, r, i, id, reply, index;

	va_start(ap, flag);
	mode = va_arg(ap, int);
	va_end(ap);
	_sceFsWaitS();
	if (_fs_init == 0)
		sceFsInit();
	if (_fs_version() != 0) {
		_sceFsSigSema();
		return -SCE_EVERSIONMISS;
	}
	iob = new_iob();
	if (iob == 0) {
		_sceFsSigSema();
		return -SCE_ENODEV;
	}
	i = 0;
	_send_data[20] = path[0];
	if (path[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[20 + i] = path[i];
		} while (path[i] != 0);
	}
	if (i == 1024) {
		i = 1023;
		_send_data[1043] = 0;
	}
	index = iob - _iob;
	sd[3] = flag & 0x6fffffff;
	sd[4] = mode;
	*(u_int *)&_send_data[1044] = index;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[1] = (u_int)&reply;
	sd[0] = id;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 0, 0, _send_data, 1048, _rcv_data_rpc, 4, 0, 0);
	if (r < 0) {
		DeleteSema(id);
		_sceFsSigSema();
		return -11;
	}
	_sceFsSigSema();
	if (*(volatile int *)(0x20000000 | (u_int)_rcv_data_rpc) == 0) {
		DeleteSema(id);
		return -11;
	}
	WaitSema(id);
	DeleteSema(id);
	if (reply < 0) {
		WaitSema(_fs_iob_semid);
		iob->flag = 0;
		SignalSema(_fs_iob_semid);
		return reply;
	}
	WaitSema(_fs_iob_semid);
	iob->flag |= flag;
	iob->fd = reply;
	SignalSema(_fs_iob_semid);
	return index;
}

/* Migrated to the semaphore/completion-sema scheme: the fno=1 request
 * grows from 2.0's [12..15]=fd alone to [12..15]=fd, [16..19]=iob
 * index (iob - _iob, so 16 * index == sizeof(struct Iob)).  Locks
 * _fs_semid for the whole call, but releases it (and marks
 * iob->flag=0) right after the RPC call returns, before waiting on
 * the fresh per-call completion semaphore -- same shape _sceCallCode
 * already established.  Final return value clamps a non-negative
 * reply to plain 0, confirmed from the object (slt+movn), not a
 * guess. */
int
sceClose(int fd)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	struct SemaParam sp;
	int r, id, reply;

	_sceFsWaitS();
	if (_fs_init == 0) {
		_sceFsSigSema();
		return -1;
	}
	if (iob == 0 || iob->flag == 0) {
		_sceFsSigSema();
		return -SCE_EBADF;
	}
	sd[3] = iob->fd;
	sd[4] = iob - _iob;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 1, 0, _send_data, 20, _rcv_data_rpc, 4, 0, 0);
	if (r < 0) {
		DeleteSema(id);
		_sceFsSigSema();
		return -11;
	}
	iob->flag = 0;
	_sceFsSigSema();
	if (*(volatile int *)(0x20000000 | (u_int)_rcv_data_rpc) != 0) {
		WaitSema(id);
		DeleteSema(id);
		return reply >= 0 ? 0 : reply;
	}
	DeleteSema(id);
	return -11;
}

/* Migrated to the semaphore/completion-sema scheme, same shape as
 * sceClose above, plus one new piece: when the caller's iob is
 * SCE_NOWAIT (flag&0x8000), the request is registered in the new
 * 32-slot _sceFs_q async-completion queue (guarded by its own
 * _fs_fsq_semid, separate from the general _fs_semid) instead of
 * being waited on -- confirmed via the object: slot 0 is checked as
 * a fast path before the general 32-slot scan, and a queued
 * request's _send_data[0] (the completion semaphore id) is negated
 * in place, presumably the tag the IOP/interrupt side uses to tell a
 * queued request apart from a plain synchronous one.  A NOWAIT call
 * returns 0 immediately after dispatch, without waiting on its own
 * completion semaphore at all (the queue is the only place that
 * semaphore id is now recorded). */
int
sceLseek(int fd, int offset, int base)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	struct SemaParam sp;
	u_int flag;
	int r, id, reply, i;

	_sceFsWaitS();
	if (_fs_init == 0) {
		_sceFsSigSema();
		return -1;
	}
	if (iob == 0 || (flag = iob->flag) == 0) {
		_sceFsSigSema();
		return -SCE_EBADF;
	}
	sd[3] = iob->fd;
	sd[4] = offset;
	sd[5] = base;
	sd[6] = iob - _iob;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[2] = 4;
	sd[1] = (u_int)&reply;
	sd[0] = id;
	if (flag & 0x8000) {
		_sceFsIobSemaMK();
		WaitSema(_fs_fsq_semid);
		if (_sceFs_q[0] == -1) {
			_sceFs_q[0] = id;
			sd[0] = -id;
		} else {
			for (i = 1; i < 32; i++) {
				if (_sceFs_q[i] == -1) {
					_sceFs_q[i] = sd[0];
					sd[0] = -sd[0];
					break;
				}
			}
		}
		SignalSema(_fs_fsq_semid);
	}
	r = sceSifCallRpc(&_cd, 4, 0, _send_data, 28, _rcv_data_rpc, 4, 0, 0);
	if (r < 0) {
		DeleteSema(id);
		_sceFsSigSema();
		return -11;
	}
	_sceFsSigSema();
	if (*(volatile int *)(0x20000000 | (u_int)_rcv_data_rpc) != 0) {
		if (flag & 0x8000) {
			DeleteSema(id);
			return 0;
		}
		WaitSema(id);
		DeleteSema(id);
		return reply;
	}
	DeleteSema(id);
	return -11;
}

/* Migrated to the semaphore/completion-sema scheme (fno 2), same
 * shape as sceLseek/sceWrite. Request payload is [12]=fd, [16]=buf,
 * [20]=size, [28]=iob index (offset 24 unused/reserved, confirmed
 * from the object -- ssize is a fixed 32). New at 2.4: an
 * unconditional second sceSifWriteBackDCache(_send_data, 32) flushes
 * the request itself before the RPC call, not just the caller's buf
 * -- 2.0 never did this. No callback/data pointer is passed to
 * sceSifCallRpc any more (2.0's fs_read_intr + _intr_data 7th/8th
 * args are gone) -- the actual read data now arrives through the
 * separate, already-registered _sceFs_Rcv_Intr SIF handler instead,
 * which signals this call's own completion semaphore once the data
 * copy is done (see that function's own comment). */
int
sceRead(int fd, void *buf, int size)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	struct SemaParam sp;
	u_int flag;
	int r, id, reply, index;

	_sceFsWaitS();
	if (_fs_init == 0) {
		_sceFsSigSema();
		return -1;
	}
	if (iob == 0 || (flag = iob->flag) == 0) {
		_sceFsSigSema();
		return -SCE_EBADF;
	}
	sd[3] = iob->fd;
	index = iob - _iob;
	sd[7] = index;
	sd[4] = (u_int)buf;
	sd[5] = size;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[2] = 4;
	sd[1] = (u_int)&reply;
	sd[0] = id;
	if (flag & 0x8000) {
		_sceFsIobSemaMK();
		WaitSema(_fs_fsq_semid);
		if (_sceFs_q[0] == -1) {
			_sceFs_q[0] = id;
			sd[0] = -id;
		} else {
			int i;
			for (i = 1; i < 32; i++) {
				if (_sceFs_q[i] == -1) {
					_sceFs_q[i] = sd[0];
					sd[0] = -sd[0];
					break;
				}
			}
		}
		SignalSema(_fs_fsq_semid);
	}
	if ((flag & 0x20000000) == 0)
		sceSifWriteBackDCache(buf, size);
	sceSifWriteBackDCache(_send_data, 32);
	r = sceSifCallRpc(&_cd, 2, 0, _send_data, 32, _rcv_data_rpc, 4, 0, 0);
	if (r < 0) {
		DeleteSema(id);
		_sceFsSigSema();
		return -11;
	}
	_sceFsSigSema();
	if (*(volatile int *)(0x20000000 | (u_int)_rcv_data_rpc) != 0) {
		if (flag & 0x8000) {
			DeleteSema(id);
			return 0;
		}
		WaitSema(id);
		DeleteSema(id);
		return reply;
	}
	DeleteSema(id);
	return -11;
}

/* Migrated to the semaphore/completion-sema scheme, same shape as
 * sceLseek (fno 3): request payload is [12]=fd, [16]=buf (now sent
 * unconditionally, not just when aligned like 2.0), [20]=size,
 * [24]=n (the misalignment header length), [28..43]=n bytes of
 * inline uncached-copied header data, [44]=iob index -- ssize is a
 * fixed 48. NOWAIT registration into _sceFs_q is identical to
 * sceLseek's. */
int
sceWrite(int fd, const void *buf, int size)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	struct SemaParam sp;
	u_int flag;
	int r, n, i, id, reply, index;
	const u_char *p;

	_sceFsWaitS();
	if (_fs_init == 0) {
		_sceFsSigSema();
		return -1;
	}
	if (iob == 0 || (flag = iob->flag) == 0) {
		_sceFsSigSema();
		return -SCE_EBADF;
	}
	sd[3] = iob->fd;
	index = iob - _iob;
	sd[11] = index;
	sd[4] = (u_int)buf;
	sd[5] = size;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[2] = 4;
	sd[1] = (u_int)&reply;
	sd[0] = id;
	if (flag & 0x8000) {
		_sceFsIobSemaMK();
		WaitSema(_fs_fsq_semid);
		if (_sceFs_q[0] == -1) {
			_sceFs_q[0] = id;
			sd[0] = -id;
		} else {
			for (i = 1; i < 32; i++) {
				if (_sceFs_q[i] == -1) {
					_sceFs_q[i] = sd[0];
					sd[0] = -sd[0];
					break;
				}
			}
		}
		SignalSema(_fs_fsq_semid);
	}
	if (((u_int)buf & 0xf) != 0)
		n = 16 - ((u_int)buf & 0xf);
	else
		n = 0;
	if (size < n)
		n = size;
	if ((flag & 0x20000000) == 0)
		sceSifWriteBackDCache((void *)buf, size);
	buf = (const void *)(0x20000000 | (u_int)buf);
	sd[6] = n;
	p = (const u_char *)buf;
	if (n > 0) {
		for (i = 0; i < n; i++)
			_send_data[28 + i] = p[i];
	}
	r = sceSifCallRpc(&_cd, 3, 0, _send_data, 48, _rcv_data_rpc, 4, 0, 0);
	if (r < 0) {
		DeleteSema(id);
		_sceFsSigSema();
		return -11;
	}
	_sceFsSigSema();
	if (*(volatile int *)(0x20000000 | (u_int)_rcv_data_rpc) != 0) {
		if (flag & 0x8000) {
			DeleteSema(id);
			return 0;
		}
		WaitSema(id);
		DeleteSema(id);
		return reply;
	}
	DeleteSema(id);
	return -11;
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
