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
 * 2.4 diff-forward: COMPLETE, retargeted to the GENUINE 2.4.2
 * (DTL-S2324, "PsIIlibkernl2420").  12 functions -> 39, in the
 * object's own .text order, .data (148B), .rodata (109B -- including
 * the compiler-emitted 25-entry jump table backing _sceFs_Rcv_Intr's
 * switch, a machine-checked proof of the case structure) and .bss
 * (5056B) all byte-exact against the 2.4.2 archive.  The first
 * landing targeted /usr/local/sce_24's filestub.o, which turned out
 * to be the 2.5-era build; the 2.4.2 differences, all landed:
 * NO double-buffered receive (one 1088B _rcv_data_cmd, no
 * ee_retbuf_sel/_fs_rcv_bufdbl, sceFsInit's handshake sends/receives
 * one word and reads back only the version), sceFsInit's and
 * scePowerOffHandler's DIntr/EIntr brackets are UNGATED (no
 * saved-enable flag), the NOWAIT queue arms take _fs_fsq_semid
 * without the _sceFsIobSemaMK() call, sceRead writes back 164 bytes
 * of the receive buffer before its RPC, sceIoctl keeps its arg in a
 * function-local STATIC (ip0, SCE's own symbol) that every later use
 * reads back, and _sceFs_Rcv_Intr copies its header through a stack
 * array and completes dirent/stat via struct assignment (expanded
 * inline) rather than memcpy calls.  The 2.5.4-shape version of this
 * file is in git history (c9fea2c^).
 *
 * Earlier compiler findings that still hold: the reference's
 * void-tail-sibcall/value-tail-jal asymmetry (see _sceFsSigSema vs
 * sceRemove) is 2.9-ee's exact default behavior and unproducible by
 * 2.96 under any flag.  The 2.4.2 object shows mixed
 * 990721/991111-class textures per function (some loops padded, some
 * not), consistent with the interim-builder fingerprint documented
 * for diei.o -- functions verify at matching instruction counts
 * under one or the other, with register/scheduling texture remaining.
 *
 * Architecture summary: a semaphore layer (_sceFsIobSemaMK/
 * _sceFsSemInit/_sceFsWaitS/_sceFsSigSema backing _fs_iob_semid/
 * _fs_fsq_semid/_fs_semid) replaces 2.0's di/ei brackets; every RPC
 * gets a fresh per-call completion semaphore, released-early general
 * mutex, and its actual data delivered through _sceFs_Rcv_Intr, the
 * one globally-registered SIF handler (replacing 2.0's per-call
 * fs_read_intr callback); SCE_NOWAIT requests are registered in the
 * 32-slot _sceFs_q queue and reaped by the handler instead of
 * waited on; _sceCallCode is the shared "path+fno" dispatcher for
 * the five thin wrappers.  Per-function fnos, request layouts, and
 * the faithfully-reproduced SCE quirks (sceDread's WaitSema-on-
 * failure deadlock, sceSymlink/sceReadlink's inherited
 * _sceFsWaitS(17) from their sceRename copy-paste ancestry,
 * sceIoctl2's dead [1052] store, sceMount's missing NULL check) are
 * documented at each function.
 *
 * Remaining residuals are register-allocation/scheduling texture
 * only (every function is within a few instructions of its
 * reference; 7 fully EXACT), with one still-open exception: sceOpen's
 * `...` prologue spills 4 FPRs the reference doesn't -- tried ISO
 * varargs, fixed-arity, and K&R forms, none reproduce the GPR-only
 * spill, kept the behaviorally-correct ISO form.  See
 * LIBKERNL-PLAN.md's "Progress, 2026-08-25/26" sections for the full
 * per-function history.  The 2.4.2 reference disc (see
 * ps2-sdk-242-disc-found memory note) differs from the sce_24
 * reference in 5 of these functions -- a direct 2.4.2 cross-check is
 * a possible future refinement, not a correctness gap against the
 * sce_24 target this file is verified against.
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
static int _fs_init = 0;		/* .data+0x84 */
static int _fs_semid = -1;		/* .data+0x8c */
static int _fs_iob_semid = -1;		/* .data+0x90 */
static int _fs_fsq_semid = -1;		/* .data+0x94 */
/* _fswildcard (.data+0x98) is defined further down, between
 * _sceFs_Rcv_Intr and _fs_version -- its definition point places its
 * "...." string AFTER the switch jump table in .rodata, matching the
 * reference's section layout (.data order is unaffected: it stays the
 * last .data item either way). */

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
static u_char _rcv_data_cmd[1088] __attribute__((aligned(64)));
/* 32 entries at 2.4, up from 2.0's 16 -- confirmed via the object's
 * .bss layout (_iob spans exactly 512B = 32 * sizeof(struct Iob)
 * before _cd). */
static struct Iob _iob[32];
static struct SifClient _cd;
static u_char _fsversion[4];
/* New at 2.4: per-handler context blocks registered with
 * sceSifAddCmdHandler for the new _sceFs_Rcv_Intr/_sceFs_Poff_Intr
 * callbacks (fnos 0x80000011/0x80000013). 64B each, matching the
 * object's .bss spacing. The Poff block's layout is now known
 * (handler function pointer + its argument -- see scePowerOffHandler/
 * _sceFs_Poff_Intr below); the Rcv block's word at offset 12 carries
 * the buffer-half selector _sceFs_Rcv_Intr reads, the rest is
 * untouched by anything reversed so far. */
static u_char _sif_FsRcv_Data[64] __attribute__((aligned(64)));
struct PoffData {
	void (*func)(void *);
	void *arg;
	u_char pad[56];		/* keeps the real 64B .bss footprint */
};
static struct PoffData _sif_FsPoff_Data __attribute__((aligned(64)));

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
	u_int hdr[4];
	int i;

	(void)pkt;
	(void)harg;
	memcpy(&hdr[0], (void *)(0x20000000 | (u_int)_rcv_data_cmd), 4);
	memcpy(&hdr[1], (void *)(0x20000000 | ((u_int)_rcv_data_cmd + 4)), 4);
	memcpy(&hdr[2], (void *)(0x20000000 | ((u_int)_rcv_data_cmd + 8)), 4);
	memcpy(&hdr[3], (void *)(0x20000000 | ((u_int)_rcv_data_cmd + 12)), 4);
	if ((int)hdr[0] >= 0)
		memcpy((void *)hdr[2],
		    (void *)(0x20000000 | ((u_int)_rcv_data_cmd + 16)),
		    hdr[3]);
	switch ((int)hdr[1]) {
	case 2: {		/* sceRead: 2.0's fs_read_intr, verbatim at +20 */
		int *d = (int *)(0x20000000 | ((u_int)_rcv_data_cmd + 20));
		u_char *s, *q;

		if (d[0] > 0) {
			q = (u_char *)d[2];
			s = (u_char *)d + 16;
			for (i = 0; i < d[0]; i++)
				q[i] = s[i];
		}
		if (d[1] > 0) {
			q = (u_char *)d[3];
			s = (u_char *)d + 80;
			for (i = 0; i < d[1]; i++)
				q[i] = s[i];
		}
		break;
	}
	case 11: {		/* sceDread: one whole dirent, struct assign */
		u_int adr;

		memcpy(&adr,
		    (void *)(0x20000000 | ((u_int)_rcv_data_cmd + 20)), 4);
		*(struct sce_dirent *)adr =
		    *(struct sce_dirent *)(0x20000000 |
		    ((u_int)_rcv_data_cmd + 24));
		break;
	}
	case 12: {		/* sceGetstat: one whole stat block */
		u_int adr;

		memcpy(&adr,
		    (void *)(0x20000000 | ((u_int)_rcv_data_cmd + 20)), 4);
		*(struct sce_stat *)adr =
		    *(struct sce_stat *)(0x20000000 |
		    ((u_int)_rcv_data_cmd + 24));
		break;
	}
	case 23:		/* sceDevctl }  length-prefixed result */
	case 25:		/* sceReadlink } buffer, capped at    */
	case 26: {		/* sceIoctl2  } 1024 bytes            */
		u_int adr, n;

		memcpy(&adr,
		    (void *)(0x20000000 | ((u_int)_rcv_data_cmd + 20)), 4);
		memcpy(&n,
		    (void *)(0x20000000 | ((u_int)_rcv_data_cmd + 24)), 4);
		if (n > 1024)
			n = 1024;
		memcpy((void *)adr,
		    (void *)(0x20000000 | ((u_int)_rcv_data_cmd + 28)), n);
		break;
	}
	}
	if ((int)hdr[0] < 0) {
		int id = -(int)hdr[0];

		hdr[0] = id;
		i = 0;
		while (_sceFs_q[i] != id) {
			i++;
			if (i >= 32)
				return;
		}
		_sceFs_q[i] = -1;
	} else
		iSignalSema(hdr[0]);
}

/* A `const char *` pointer into .rodata (confirmed via the object's
 * .rel.data: R_MIPS_32 .rodata at .data+0x98, exact same shape as
 * eeloadfile.o's _lf_wild), not a plain flag.  Defined HERE, after
 * _sceFs_Rcv_Intr, so its "...." string lands after that function's
 * switch jump table in .rodata, matching the reference. */
static const char *_fswildcard = "....";	/* .data+0x98 */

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

/* Takes the caller's own wire fno and returns 0 -- both confirmed
 * from the object (every caller loads its fno into $a0 for this call,
 * sceOpen passing a literal 0, scePowerOffHandler 27; and the
 * epilogue zeroes $v0).  The argument is never used here -- likely a
 * debug/trace hook in some other SCE build -- but it's part of the
 * real signature, not delay-slot noise. */
static int
_sceFsWaitS(int code)
{
	_sceFsSemInit();
	WaitSema(_fs_semid);
	return 0;
}

static void
_sceFsSigSema(void)
{
	SignalSema(_fs_semid);
}

/* New at 2.4: registers a power-off notification handler, returning
 * the previous one.  Passes 27 as its _sceFsWaitS code -- purely
 * local otherwise (no RPC at all): the handler/arg pair lands in
 * _sif_FsPoff_Data under a DIntr/EIntr bracket, and _sceFs_Poff_Intr
 * above delivers it.  Note the store order (old saved, then arg,
 * then func) matches the object -- func is written last so the
 * handler can never fire with a stale arg. */
int *
scePowerOffHandler(void (*func)(void *), void *addr)
{
	struct PoffData *p = &_sif_FsPoff_Data;
	int *old;

	_sceFsWaitS(27);
	if (_fs_init == 0)
		sceFsInit();
	DIntr();
	old = (int *)_sif_FsPoff_Data.func;
	p->arg = addr;
	_sif_FsPoff_Data.func = func;
	EIntr();
	_sceFsSigSema();
	return old;
}

/* New at 2.4: the power-off SIF cmd handler (fno 0x80000013).  Calls
 * the handler scePowerOffHandler registered (if any), through the
 * harg parameter, not the global -- confirmed from the object's
 * $a1-relative loads.  The trailing raw `sync; ei` (unconditional,
 * not EIntr()) is SCE's own inconsistency, same class as
 * _sceSifCmdIntrHdlr's trailing `sync;ei` in sifcmd.c -- reproduced
 * as observed. */
static void
_sceFs_Poff_Intr(void *pkt, void *harg)
{
	struct PoffData *h = (struct PoffData *)harg;

	if (h->func)
		h->func(h->arg);
	__asm__ volatile("sync\n\tei" ::: "memory");
}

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
 * _fsversion -- both read through the uncached window with the same
 * 4-byte-memcpy idiom _sceFs_Rcv_Intr's header uses, and the Poff
 * block gets the same mixed pointer/global addressing as
 * scePowerOffHandler (both confirmed against the object). */
int
sceFsInit(void)
{
	static u_int rcv_adr;
	struct PoffData *pd = &_sif_FsPoff_Data;
	int r;
	struct Iob *p;

	sceSifInitRpc(0);
	_sif_FsPoff_Data.func = 0;
	DIntr();
	pd->arg = 0;
	sceSifAddCmdHandler(0x80000011, _sceFs_Rcv_Intr, _sif_FsRcv_Data);
	sceSifAddCmdHandler(0x80000013, _sceFs_Poff_Intr, pd);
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
	rcv_adr = (u_int)_rcv_data_cmd;
	r = sceSifCallRpc(&_cd, 0xff, 0, &rcv_adr, 4, _rcv_data_rpc, 4, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	memcpy(_fsversion, (void *)(0x20000000 | (u_int)_rcv_data_rpc), 4);
	_fs_init = 1;
	return 0;
}

/* 2.4 gains the same wildcard escape eeloadfile.o's _lf_version got:
 * a version mismatch is forgiven if EITHER side (the IOP-reported
 * version or this library's own klibinfo tag) is the "...."
 * wildcard.  Note the return value also changes meaning slightly:
 * 2.0 returned memcmp's raw result, 2.4 normalizes to 0/1
 * (confirmed: sltu against zero in the object). */
static int
_fs_version(void)
{
	int r = 0;

	if (memcmp(_fsversion, __ps2_klibinfo__ + 12, 4) != 0 &&
	    memcmp(_fsversion, _fswildcard, 4) != 0)
		r = memcmp(__ps2_klibinfo__ + 12, _fswildcard, 4) != 0;
	return r;
}

int
sceFsReset(void)
{
	_fs_init = 0;
	memset(_fsversion, 0, 4);
	return 0;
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
	_sceFsWaitS(0);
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

	_sceFsWaitS(1);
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

	_sceFsWaitS(4);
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
		WaitSema(_fs_fsq_semid);
		if (_sceFs_q[0] == -1) {
			_sceFs_q[0] = sd[0];
			sd[0] = -sd[0];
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

	_sceFsWaitS(2);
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
		WaitSema(_fs_fsq_semid);
		if (_sceFs_q[0] == -1) {
			_sceFs_q[0] = sd[0];
			sd[0] = -sd[0];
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
	sceSifWriteBackDCache(_rcv_data_cmd, 164);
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

	_sceFsWaitS(3);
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
		WaitSema(_fs_fsq_semid);
		if (_sceFs_q[0] == -1) {
			_sceFs_q[0] = sd[0];
			sd[0] = -sd[0];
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

/* Migrated to the semaphore/completion-sema scheme (fno 5), and grows
 * real new cmd handling (fnos confirmed from the object, not
 * guessed):
 *  - cmd 1 (was: SCE_FS_EXECUTING via sceSifCheckStatRpc) is now a
 *    purely local check: "is anything currently queued" is answered
 *    by scanning _sceFs_q for any non-(-1) slot, under _fs_fsq_semid
 *    -- sceSifCheckStatRpc is gone entirely, matching the new NOWAIT/
 *    _sceFs_q infrastructure replacing the old IOP round trip.
 *  - cmd 2/3 are new: a plain word (cmd 2) or doubleword (cmd 3) read
 *    of the same field, offset 16 into the currently-selected
 *    _rcv_data_cmd half (via ee_retbuf_sel) -- likely a last-transfer
 *    size query, 32- vs 64-bit width picked by which cmd the caller
 *    uses.
 *  - Every other cmd value (0 included) is a general passthrough:
 *    if arg is non-NULL, a fixed 1024 bytes starting at *arg* are
 *    copied into the request (length marker set to 1024); if NULL,
 *    nothing is copied (length marker 0) -- confirmed via the
 *    object: always exactly 1024 bytes when arg is set, not sized to
 *    whatever the specific cmd actually needs.  No NOWAIT/_sceFs_q
 *    path here at all -- ioctls are always synchronous. */
int
sceIoctl(int fd, int cmd, void *arg)
{
	/* ip0 is a function-local STATIC (SCE's own symbol, "ip0.NN" in
	 * both reference objects): the entry stores this call's arg into
	 * it unconditionally and every later use reads it back. */
	static void *ip0;
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	struct SemaParam sp;
	int r, id, reply, i;

	_sceFsWaitS(5);
	ip0 = arg;
	if (_fs_init == 0)
		sceFsInit();
	if (iob == 0 || iob->flag == 0) {
		_sceFsSigSema();
		return -SCE_EBADF;
	}
	if (cmd == 2) {
		*(u_int *)ip0 = *(volatile u_int *)(0x20000000 |
		    ((u_int)_rcv_data_cmd + 16));
		_sceFsSigSema();
		return 0;
	}
	if (cmd == 3) {
		*(uint64_t *)ip0 = *(volatile uint64_t *)(0x20000000 |
		    ((u_int)_rcv_data_cmd + 16));
		_sceFsSigSema();
		return 0;
	}
	if (cmd == 1) {
		_sceFsIobSemaMK();
		WaitSema(_fs_fsq_semid);
		*(u_int *)ip0 = 0;
		for (i = 0; i < 32; i++) {
			if (_sceFs_q[i] != -1) {
				*(u_int *)ip0 = 1;
				break;
			}
		}
		SignalSema(_fs_fsq_semid);
		_sceFsSigSema();
		return 0;
	}
	sd[3] = iob->fd;
	sd[4] = cmd;
	if (arg != 0) {
		memcpy(_send_data + 20, ip0, 1024);
		*(u_int *)&_send_data[1052] = 1024;
	} else {
		*(u_int *)&_send_data[1052] = 0;
	}
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[2] = 4;
	sd[1] = (u_int)&reply;
	sd[0] = id;
	sceSifWriteBackDCache(_send_data, 1056);
	r = sceSifCallRpc(&_cd, 5, 0, _send_data, 1056, _rcv_data_rpc, 4, 0, 0);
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

/* New at 2.4 (fno 26): the extended ioctl -- [12]=host fd,
 * [16]=request, [20..1043]=argp payload (memcpy'd, only if argp is
 * non-NULL), [1044]=bufp, [1048]=buflen, [1052]=arglen; ssize 1056
 * after a WriteBackDCache of the same.  The result data lands in
 * bufp via _sceFs_Rcv_Intr's selector-26 case.  One faithfully-kept
 * quirk: the argp==NULL arm zeroes [1052] and the common path then
 * overwrites it with arglen regardless -- a dead store gcc 2.9
 * doesn't eliminate, so it's visibly part of SCE's source. */
int
sceIoctl2(int fd, int request, const void *argp, u_int arglen,
          void *bufp, u_int buflen)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	struct SemaParam sp;
	int r, id, reply;

	_sceFsWaitS(26);
	if (_fs_init == 0)
		sceFsInit();
	if (iob == 0 || iob->flag == 0) {
		_sceFsSigSema();
		return -SCE_EBADF;
	}
	if (arglen >= 1025 || buflen >= 1025) {
		_sceFsSigSema();
		return -SCE_EINVAL;
	}
	if (argp == 0)
		*(u_int *)&_send_data[1052] = 0;
	else
		memcpy(_send_data + 20, argp, arglen);
	sd[3] = iob->fd;
	sd[4] = request;
	*(u_int *)&_send_data[1052] = arglen;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	*(u_int *)&_send_data[1044] = (u_int)bufp;
	*(u_int *)&_send_data[1048] = buflen;
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	sceSifWriteBackDCache(_send_data, 1056);
	r = sceSifCallRpc(&_cd, 26, 0, _send_data, 1056, _rcv_data_rpc, 4, 0, 0);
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

	_sceFsWaitS(fno);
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

/* New at 2.4, thin _sceCallCode wrappers (fnos confirmed via the
 * object): sceRemove=6, sceRmdir=8, sceDelDrv=16, sceChdir=18,
 * sceUmount=21. */
int
sceRemove(const char *filename)
{
	return _sceCallCode(filename, 6);
}

/* New at 2.4 (fno 7): _sceCallCode's whole body duplicated (SCE's
 * copy-paste style, same as eeloadfile.o's sceSifStopModule) rather
 * than shared, because the request grows a flag word at [12] pushing
 * the path to [16] -- ssize i+17.  Same direct-array-test path-copy
 * idiom as _sceCallCode/sceOpen. */
int
sceMkdir(const char *dirname, int flag)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;

	_sceFsWaitS(7);
	if (_fs_init == 0)
		sceFsInit();
	i = 0;
	_send_data[16] = dirname[0];
	if (dirname[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[16 + i] = dirname[i];
		} while (dirname[i] != 0);
	}
	if (i == 1024) {
		i = 1023;
		_send_data[1039] = 0;
	}
	sd[3] = flag;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 7, 0, _send_data, i + 17, _rcv_data_rpc, 4, 0, 0);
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

int
sceRmdir(const char *dirname)
{
	return _sceCallCode(dirname, 8);
}

/* New at 2.4 (fno 14): path@[12] (NUL cap 1035), optional
 * blkdevname@[1036] (a NULL pointer stores a single 0 byte instead --
 * the only path-taking function here that checks), arglen >= 1025
 * rejected with -SCE_E2BIG, arg bytes@[2060], arglen@[3084]; fixed
 * ssize 3088 after WriteBackDCache -- the largest request in the
 * member, which is what sizes _send_data at 3136. */
int
sceFormat(const char *path, const char *blkdevname, void *arg, int arglen)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;
	u_char *p;

	_sceFsWaitS(14);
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
	if (i == 1024)
		_send_data[1035] = 0;
	if (blkdevname != 0) {
		i = 0;
		_send_data[1036] = blkdevname[0];
		if (blkdevname[0] != 0) {
			do {
				i++;
				if (i >= 1024)
					break;
				_send_data[1036 + i] = blkdevname[i];
			} while (blkdevname[i] != 0);
		}
		if (i == 1024)
			_send_data[2059] = 0;
	} else {
		_send_data[1036] = 0;
	}
	if (arglen >= 1025) {
		_sceFsSigSema();
		return -7;
	}
	if (arglen > 0) {
		p = (u_char *)arg;
		for (i = 0; i < arglen; i++)
			_send_data[2060 + i] = p[i];
	}
	*(u_int *)&_send_data[3084] = arglen;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	sceSifWriteBackDCache(_send_data, 3088);
	r = sceSifCallRpc(&_cd, 14, 0, _send_data, 3088, _rcv_data_rpc, 4, 0, 0);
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

/* New at 2.4 (fno 15): registers an EE-side driver descriptor with
 * the IOP file server -- the single argument goes across raw at [12],
 * ssize 16.  Not declared in any SDK header this project carries, so
 * the pointer-typed parameter is this reconstruction's choice; the
 * wire format only needs one word.  Note the RPC-failure return is
 * -1 here, not the -11 every sibling uses. */
int
sceAddDrv(void *drv)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, id, reply;

	_sceFsWaitS(15);
	if (_fs_init == 0)
		sceFsInit();
	sd[3] = (u_int)drv;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 15, 0, _send_data, 16, _rcv_data_rpc, 4, 0, 0);
	if (r < 0) {
		DeleteSema(id);
		_sceFsSigSema();
		return -1;
	}
	_sceFsSigSema();
	if (*(volatile int *)(0x20000000 | (u_int)_rcv_data_rpc) != 0) {
		WaitSema(id);
		DeleteSema(id);
		return reply;
	}
	DeleteSema(id);
	return -1;
}

int
sceDelDrv(const char *name)
{
	return _sceCallCode(name, 16);
}

/* New at 2.4 (fno 9): composition of already-landed pieces -- init
 * check under the general mutex (immediately released), a fresh iob
 * from new_iob, then the path goes over _sceCallCode.  The iob update
 * afterward is under the iob lock, one Wait per branch sharing a
 * single Signal (confirmed shape: two WaitSema call sites, one
 * SignalSema).  Success returns the iob INDEX (like sceOpen), not the
 * host fd. */
int
sceDopen(const char *dirname)
{
	struct Iob *iob;
	int r;

	_sceFsWaitS(9);
	if (_fs_init == 0)
		sceFsInit();
	_sceFsSigSema();
	iob = new_iob();
	if (iob == 0)
		return -SCE_ENODEV;
	r = _sceCallCode(dirname, 9);
	if (r < 0) {
		WaitSema(_fs_iob_semid);
		iob->flag = 0;
	} else {
		WaitSema(_fs_iob_semid);
		iob->fd = r;
		r = iob - _iob;
	}
	SignalSema(_fs_iob_semid);
	return r;
}

/* New at 2.4 (fno 10): same shape as sceClose but the request carries
 * only the host fd -- no iob-index word, though ssize stays 20, so
 * the [16] word goes across stale (confirmed from the object; SCE
 * didn't shrink the send size). Same >=0-clamps-to-0 return. */
int
sceDclose(int fd)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	struct SemaParam sp;
	int r, id, reply;

	_sceFsWaitS(10);
	if (_fs_init == 0) {
		_sceFsSigSema();
		return -1;
	}
	if (iob == 0 || iob->flag == 0) {
		_sceFsSigSema();
		return -SCE_EBADF;
	}
	sd[3] = iob->fd;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 10, 0, _send_data, 20, _rcv_data_rpc, 4, 0, 0);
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

/* New at 2.4 (fno 11): request is [12]=fd, [16]=buf, ssize 32 (the
 * trailing words stale, same as sceDclose).  The dirent itself
 * arrives via _sceFs_Rcv_Intr's selector-11 case -- a 324-byte copy,
 * exactly sizeof(struct sce_dirent), to the pointer at half+20 --
 * which is also what confirmed the completion-selector == wire-fno
 * mapping.  One faithfully-reproduced SCE bug: the RPC-failure path
 * calls WaitSema on the per-call completion semaphore (which can
 * never be signaled, since the call itself failed) where every
 * sibling function calls DeleteSema -- a deadlock, and the semaphore
 * leaks.  Confirmed from the relocation, not a misread. */
int
sceDread(int fd, struct sce_dirent *buf)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	struct SemaParam sp;
	int r, id, reply;

	_sceFsWaitS(11);
	if (_fs_init == 0) {
		_sceFsSigSema();
		return -1;
	}
	if (iob == 0 || iob->flag == 0) {
		_sceFsSigSema();
		return -SCE_EBADF;
	}
	sd[3] = iob->fd;
	sd[4] = (u_int)buf;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 11, 0, _send_data, 32, _rcv_data_rpc, 4, 0, 0);
	if (r < 0) {
		WaitSema(id);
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

/* New at 2.4 (fno 12): sceMkdir's shape with the stat-buffer pointer
 * at [12] instead of the flag word (the stat data itself comes BACK
 * via _sceFs_Rcv_Intr's selector-12 case, straight into that
 * pointer).  Note the DIFFERENT path-copy idiom from sceMkdir: this
 * one goes through a u_char temp (plain bnez, no sign-shift --
 * confirmed from the object), the same spelling iopheap.o's
 * sceSifLoadIopHeap established.  Different SCE hands, reproduced
 * per-function as observed. */
int
sceGetstat(const char *name, struct sce_stat *buf)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;
	u_char c;

	_sceFsWaitS(12);
	if (_fs_init == 0)
		sceFsInit();
	i = 0;
	c = name[0];
	_send_data[16] = c;
	if (c != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			c = name[i];
			_send_data[16 + i] = c;
		} while (c != 0);
	}
	if (i == 1024) {
		i = 1023;
		_send_data[1039] = 0;
	}
	sd[3] = (u_int)buf;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 12, 0, _send_data, i + 17, _rcv_data_rpc, 4, 0, 0);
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

/* New at 2.4 (fno 13): the outbound-stat variant -- [12]=cbit,
 * [16..79]=the caller's whole 64-byte sce_stat memcpy'd into the
 * request, [80...]=path (u_char-temp copy idiom, truncation NUL at
 * 1103), ssize i+81, with an explicit
 * sceSifWriteBackDCache(_send_data, 1104) before the call. */
int
sceChstat(const char *name, struct sce_stat *buf, u_int cbit)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;
	u_char c;

	_sceFsWaitS(13);
	if (_fs_init == 0)
		sceFsInit();
	i = 0;
	c = name[0];
	_send_data[80] = c;
	if (c != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			c = name[i];
			_send_data[80 + i] = c;
		} while (c != 0);
	}
	if (i == 1024) {
		i = 1023;
		_send_data[1103] = 0;
	}
	memcpy(_send_data + 16, buf, sizeof(struct sce_stat));
	sd[3] = cbit;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	sceSifWriteBackDCache(_send_data, 1104);
	r = sceSifCallRpc(&_cd, 13, 0, _send_data, i + 81, _rcv_data_rpc, 4, 0, 0);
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

/* New at 2.4 (fno 17): two back-to-back path copies, oldname@[12]
 * (NUL cap 1035) and newname@[1036] (NUL cap 2059) -- neither
 * truncation clamps `i`, since the ssize is a fixed 2060 either way
 * (confirmed: no i=1023 stores in the object, unlike the
 * variable-ssize functions).  WriteBackDCache(2060) before the
 * call. */
int
sceRename(const char *oldname, const char *newname)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;

	_sceFsWaitS(17);
	if (_fs_init == 0)
		sceFsInit();
	i = 0;
	_send_data[12] = oldname[0];
	if (oldname[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[12 + i] = oldname[i];
		} while (oldname[i] != 0);
	}
	if (i == 1024)
		_send_data[1035] = 0;
	i = 0;
	_send_data[1036] = newname[0];
	if (newname[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[1036 + i] = newname[i];
		} while (newname[i] != 0);
	}
	if (i == 1024)
		_send_data[2059] = 0;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	sceSifWriteBackDCache(_send_data, 2060);
	r = sceSifCallRpc(&_cd, 17, 0, _send_data, 2060, _rcv_data_rpc, 4, 0, 0);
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

int
sceChdir(const char *name)
{
	return _sceCallCode(name, 18);
}

/* New at 2.4 (fno 19): flag@[16], path@[20] (NUL cap 1043, the
 * sceOpen frame slots with [12] left stale), fixed ssize 1044, no
 * writeback. */
int
sceSync(const char *path, int flag)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;

	_sceFsWaitS(19);
	if (_fs_init == 0)
		sceFsInit();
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
	if (i == 1024)
		_send_data[1043] = 0;
	sd[4] = flag;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 19, 0, _send_data, 1044, _rcv_data_rpc, 4, 0, 0);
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

/* New at 2.4 (fno 20): sceFormat's frame with two extra words --
 * fsdevname@[12], blkdevname@[1036] (NO NULL check here, unlike
 * sceFormat -- SCE's own inconsistency, a NULL blkdevname would
 * fault), arglen >= 1025 -> -SCE_E2BIG, arg bytes@[2060],
 * flag@[3084], arglen@[3088]; ssize 3092 after WriteBackDCache. */
int
sceMount(const char *fsdevname, const char *blkdevname, int flag,
         void *arg, int arglen)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;
	u_char *p;

	_sceFsWaitS(20);
	if (_fs_init == 0)
		sceFsInit();
	i = 0;
	_send_data[12] = fsdevname[0];
	if (fsdevname[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[12 + i] = fsdevname[i];
		} while (fsdevname[i] != 0);
	}
	if (i == 1024)
		_send_data[1035] = 0;
	i = 0;
	_send_data[1036] = blkdevname[0];
	if (blkdevname[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[1036 + i] = blkdevname[i];
		} while (blkdevname[i] != 0);
	}
	if (i == 1024)
		_send_data[2059] = 0;
	if (arglen >= 1025) {
		_sceFsSigSema();
		return -7;
	}
	if (arglen > 0) {
		p = (u_char *)arg;
		for (i = 0; i < arglen; i++)
			_send_data[2060 + i] = p[i];
	}
	*(u_int *)&_send_data[3088] = arglen;
	*(u_int *)&_send_data[3084] = flag;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	sceSifWriteBackDCache(_send_data, 3092);
	r = sceSifCallRpc(&_cd, 20, 0, _send_data, 3092, _rcv_data_rpc, 4, 0, 0);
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

int
sceUmount(const char *name)
{
	return _sceCallCode(name, 21);
}

/* New at 2.4 (fno 22): sceLseek's shape widened to 64 bits -- the
 * offset goes across as a full doubleword at [16..23] (`long` is 64
 * bits under this compiler), whence@[24], iob index@[28], ssize 32,
 * and the reply is likewise a 64-bit local with rsize 8.  NOWAIT
 * queueing identical to sceLseek. */
int64_t
sceLseek64(int fd, int64_t offset, int whence)
{
	u_int *sd = (u_int *)_send_data;
	struct Iob *iob = get_iob(fd);
	struct SemaParam sp;
	u_int flag;
	int r, id, i;
	int64_t reply;

	_sceFsWaitS(22);
	if (_fs_init == 0) {
		_sceFsSigSema();
		return -1;
	}
	if (iob == 0 || (flag = iob->flag) == 0) {
		_sceFsSigSema();
		return -SCE_EBADF;
	}
	sd[3] = iob->fd;
	*(int64_t *)&_send_data[16] = offset;
	sd[6] = whence;
	sd[7] = iob - _iob;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[2] = 8;
	sd[1] = (u_int)&reply;
	sd[0] = id;
	if (flag & 0x8000) {
		WaitSema(_fs_fsq_semid);
		if (_sceFs_q[0] == -1) {
			_sceFs_q[0] = sd[0];
			sd[0] = -sd[0];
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
	r = sceSifCallRpc(&_cd, 22, 0, _send_data, 32, _rcv_data_rpc, 4, 0, 0);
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

/* New at 2.4 (fno 23): devname@[12] (NUL cap 1035), arglen or buflen
 * >= 1025 -> -SCE_EINVAL, arg bytes@[1036] (unsigned length compare,
 * matching the header's uint32_t arglen), cmd@[2060], arglen@[2064],
 * bufp@[2068], buflen@[2072]; ssize 2076 after WriteBackDCache.  The
 * result data lands in bufp via _sceFs_Rcv_Intr's selector-23
 * case. */
int
sceDevctl(const char *devname, int cmd, const void *arg, u_int arglen,
          void *bufp, u_int buflen)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, id, reply;
	u_int i;
	u_char *p;

	_sceFsWaitS(23);
	if (_fs_init == 0)
		sceFsInit();
	i = 0;
	_send_data[12] = devname[0];
	if (devname[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[12 + i] = devname[i];
		} while (devname[i] != 0);
	}
	if (i == 1024)
		_send_data[1035] = 0;
	if (arglen >= 1025 || buflen >= 1025) {
		_sceFsSigSema();
		return -SCE_EINVAL;
	}
	if (arglen != 0) {
		p = (u_char *)arg;
		for (i = 0; i < arglen; i++)
			_send_data[1036 + i] = p[i];
	}
	*(u_int *)&_send_data[2064] = arglen;
	*(u_int *)&_send_data[2060] = cmd;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	*(u_int *)&_send_data[2072] = buflen;
	*(u_int *)&_send_data[2068] = (u_int)bufp;
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	sceSifWriteBackDCache(_send_data, 2076);
	r = sceSifCallRpc(&_cd, 23, 0, _send_data, 2076, _rcv_data_rpc, 4, 0, 0);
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

/* New at 2.4 (fno 24): sceRename's body with the fno changed --
 * including, faithfully, its _sceFsWaitS(17): SCE cloned sceRename
 * to write this (and sceReadlink below) and never updated the wait
 * code, so both report themselves to the wait hook as fno 17.
 * Confirmed from the object, not a transcription slip.  No
 * writeback here, unlike sceRename. */
int
sceSymlink(const char *existing, const char *newname)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;

	_sceFsWaitS(17);
	if (_fs_init == 0)
		sceFsInit();
	i = 0;
	_send_data[12] = existing[0];
	if (existing[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[12 + i] = existing[i];
		} while (existing[i] != 0);
	}
	if (i == 1024)
		_send_data[1035] = 0;
	i = 0;
	_send_data[1036] = newname[0];
	if (newname[0] != 0) {
		do {
			i++;
			if (i >= 1024)
				break;
			_send_data[1036 + i] = newname[i];
		} while (newname[i] != 0);
	}
	if (i == 1024)
		_send_data[2059] = 0;
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 24, 0, _send_data, 2060, _rcv_data_rpc, 4, 0, 0);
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

/* New at 2.4 (fno 25): another sceRename descendant (same inherited
 * _sceFsWaitS(17) copy-paste).  path@[20] (NUL cap 1043), a bufsize
 * >= 1024 is CLAMPED to 1023 rather than rejected, buf@[16],
 * bufsize@[12], and the writeback is on the CALLER's buffer (the
 * link text comes back through _sceFs_Rcv_Intr's selector-25 case
 * straight into it); ssize still a fixed 2060. */
int
sceReadlink(const char *path, char *buf, u_int bufsize)
{
	u_int *sd = (u_int *)_send_data;
	struct SemaParam sp;
	int r, i, id, reply;

	_sceFsWaitS(17);
	if (_fs_init == 0)
		sceFsInit();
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
	if (i == 1024)
		_send_data[1043] = 0;
	if (bufsize >= 1024)
		bufsize = 1023;
	sd[4] = (u_int)buf;
	sd[3] = bufsize;
	sceSifWriteBackDCache(buf, bufsize);
	sp.maxCount = 1;
	sp.initCount = 0;
	sp.option = 0;
	id = CreateSema(&sp);
	sd[0] = id;
	sd[1] = (u_int)&reply;
	sd[2] = 4;
	r = sceSifCallRpc(&_cd, 25, 0, _send_data, 2060, _rcv_data_rpc, 4, 0, 0);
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
