/* sifrpc.c -- EE-side RPC over the SIF command layer.
 *
 * 1.0's _data_table (the `struct rpc_data' analogue) is a 9-word struct:
 *   [0] pid                       [1] uncached pkt table (_packet_buffer)
 *   [2] pkt table slot count      [3] unused1 (always 0 -- see below)
 *   [4] unused2 (always 0)        [5] uncached rdata table (_free_buffer)
 *   [6] rdata table slot count    [7] rdata table ring cursor
 *   [8] active server-queue list head
 * 2.0 grows this to 11 words, splicing `ctab`/`ctablen' in between the
 * rdata fields and the ring cursor (pushing rdataidx from word[7] to
 * word[9] and actq from word[8] to word[10]) -- see "2.0 changes" below.
 * Cross-checked against ps2sdk's independently-written ee/kernel/src/
 * sifrpc.c, whose `struct rpc_data' has the exact same 11 fields in the
 * same order (it calls the growth-1.0's-unused1/unused2 pair
 * "unused1"/"unused2" too, and its own ctab equivalent
 * "client_table"/"client_table_len" splices in at the identical
 * position) -- confirming 1.0 predates the client-table addition and
 * ps2sdk's modern layout already matches 2.0's, not something ps2sdk
 * invented independently.
 *
 * Reconstructed from SCE's 1.0 sifrpc.o (DTL-S12000), then rebuilt at
 * 2.0's shape (DTL-S12010) -- 0/9 byte-identical to 1.0.  Real changes,
 * confirmed from the object and cross-checked against ps2sdk's
 * independent reimplementation of the same features:
 *
 * (1) Client-side waits move from thread-based to semaphore-based.
 *     1.0 imports GetThreadId/SleepThread/iWakeupThread; 2.0 drops
 *     GetThreadId entirely and imports CreateSema/DeleteSema/WaitSema/
 *     iSignalSema instead (confirmed via ee-nm's undefined-symbol
 *     list on both objects) -- sceSifBindRpc/CallRpc/GetOtherData now
 *     create a one-shot binary semaphore (maxCount=1, initCount=0),
 *     wait on it, then delete it, instead of sleeping the calling
 *     thread; _request_end signals it (`iSignalSema') instead of
 *     waking a thread.  The server-dispatch side (sceSifRegisterRpc/
 *     SetRpcQueue/GetNextRequest/RpcLoop, `iWakeupThread'/`SleepThread'
 *     via each queue's own `key' field) is UNCHANGED -- confirmed both
 *     names are still imported at 2.0.  freesce's own sifrpc.h already
 *     anticipated this (renamed `tid' -> `sema_id' this session; the
 *     field's offset/size are unchanged, just its runtime meaning).
 * (2) A new per-client response-packet table (`ctab'/`ctablen', backed
 *     by a new static `_free_buffer2' -- SCE's own name, recovered from
 *     the reference object's retained local symbol table, not guessed)
 *     lets a CALL response go straight to the slot matching the
 *     client's own request-packet index, instead of always cycling
 *     through the shared `_free_buffer' ring.  `_sceRpcGetPacket' now
 *     stamps a freshly-allocated packet's `recid' with its slot index
 *     packed into the upper 16 bits plus a new `PACKET_F_CTAB' tag bit
 *     (0/9 byte-identical to 1.0's simple `recid |= PACKET_F_ALLOC'
 *     read-modify-write); `_request_call' copies that `recid' into
 *     `sd->rid' (a real, non-cosmetic one-line addition, confirmed
 *     against ps2sdk's own `sd->rid = request->rec_id;'); a new
 *     `_sceRpcGetFPacket2' either indexes directly into `ctab' (when
 *     `PACKET_F_CTAB' is set and the index is in range) or falls back
 *     to the original `_sceRpcGetFPacket' otherwise; `sceSifExecRequest'
 *     picks between the two based on `sd->rid & PACKET_F_CTAB'.  `_data_
 *     table's dead unused1/unused2 second-table fallback scan in
 *     `_sceRpcGetPacket' is dropped along with this (it never had a
 *     live second table in 1.0 either).  This mechanism activates for
 *     every genuine client call (the tag bit is set unconditionally by
 *     `_sceRpcGetPacket'); `_request_bind'/`_request_rdata' are
 *     unchanged and still call the original `_sceRpcGetFPacket'
 *     directly, so BIND/RDATA responses still share the one ring.
 * (3) `sceSifCallRpc's blocking path sets `call->rmode' to a plain
 *     constant 1 instead of 1.0's `call->rmode = cd->rpcd.tid =
 *     GetThreadId();' (which happened to reuse the raw thread id as
 *     the "someone's listening" flag `sceSifExecRequest' tests) -- a
 *     real behavioural cleanup, not just the tid->sema_id rename,
 *     since a semaphore id isn't guaranteed nonzero-safe as a boolean
 *     the way this code path used to (mis)use a thread id.
 * (4) `sceSifInitRpc' gains a proper IOP-independent fast-reinit guard,
 *     `SIF_SYSREG_RPCINIT' (a new <sif.h> constant, same idea as
 *     SUBADDR/MAINADDR): if already set, skip the whole readiness
 *     announce+wait; otherwise send a `SIF_CMDC_INIT_CMD'-shaped packet
 *     (`opt=1', reusing the existing INIT_CMD dispatch sceSifInitCmd's
 *     own handshake also uses, tagged to distinguish "RPC layer is up"
 *     from "CMD layer is up") in place of 1.0's SET_SREG-abuse trick,
 *     still followed by the same `sceSifGetSreg(0)' spin-wait for the
 *     IOP's reply, then latches the new register.  Confirmed bit-for-
 *     bit against ps2sdk's own `sceSifInitRpc', which does exactly
 *     this (`SIF_SYSREG_RPCINIT'/`cmdp[3]=1'/`SIF_CMD_INIT_CMD').  The
 *     announce packet reuses `_pckt_buffer's second slot as scratch
 *     (cached address, matching the existing 1.0 fast-reinit trick's
 *     own reuse of packet-pool memory before any real RPC is live).
 *     `sceSifExitRpc' (added in the iopreset.o session, before this
 *     file had a real 2.0 shape to check it against) is confirmed
 *     byte-for-byte correct as already written -- no change needed.
 * (5) A real bug, not a 2.0 change, found while rebuilding this exact
 *     function for 2.0: 1.0's (and 2.0's) real `sceSifGetOtherData'
 *     sets `other->pktaddr = other;' right after allocating the
 *     packet -- confirmed present in BOTH reference objects -- but the
 *     1.0 landing's C source never had this line.  Added here (fixes
 *     both vintages at once, since this file replaces the shipped
 *     1.0-vintage source entirely).
 *
 * Reconstructed from SCE's 1.0 sifrpc.o (DTL-S12000), then rebuilt at
 * 2.0's shape (DTL-S12010, this session).
 *
 * 2.4 diff-forward (landed, mostly): 10 of 22 functions changed,
 * confirmed via extracted-object diff against the real 2.4 sifrpc.o.
 * Most are the same DIntr()/EIntr() swap already established for
 * cache.o/intr.o/glue.o/sifcmd.o/kprintf.o (sceSifInitRpc,
 * sceSifSetRpcQueue, sceSifRegisterRpc, sceSifRemoveRpc,
 * sceSifRemoveRpcQueue, sceSifGetNextRequest, sceSifExecRequest's
 * critical section). Two real bug fixes, not just interrupt-handling
 * refactors, confirmed the same way:
 *
 * (1) sceSifGetOtherData/sceSifBindRpc/sceSifCallRpc: every failure
 *     path that runs AFTER _sceRpcGetPacket() already succeeded now
 *     calls _sceRpcFreePacket() before returning (and DeleteSema() too,
 *     on the sceSifSendCmd-fails-after-CreateSema-succeeds path) --
 *     2.0 leaked the allocated packet (and, on that one path, the
 *     semaphore) on every one of these error returns.
 * (2) sceSifCallRpc's write-back-before-send step: when sendbuf and
 *     recvbuf are the same buffer, 2.4 does one combined
 *     sceSifWriteBackDCache(sendbuf, ssize < rsize ? ssize : rsize)
 *     call instead of 2.0's plain "skip the second call entirely,
 *     rely on the first" -- confirmed via the reference's slt+movz
 *     min() idiom, no size boilerplate lever found to reproduce
 *     literally as anything but a ?: expression.
 *
 * Not landed: sceSifExecRequest's DMA-send tail (after the critical-
 * section swap already applied) still shows a real, not-yet-traced
 * gap around a retry-looking check against sceSifSetDma's result --
 * left as-is rather than guess. _sceRpcGetPacket/_sceRpcFreePacket/
 * _sceRpcGetFPacket/_sceRpcGetFPacket2/_request_end/_search_svdata/
 * _request_bind/_request_call/_request_rdata/sceSifExitRpc/
 * sceSifCheckStatRpc/sceSifRpcLoop are all unchanged carryovers,
 * confirmed via extracted-object diff.
 */
#include "libkernl.h"
#include "eekernel.h"
#include <sif.h>
#include <sifcmd.h>
#include <sifrpc.h>

#define UNCACHED(p)	((void *)((int)(p) | 0x20000000))

#define RPC_PACKET_SIZE	64
#define PACKET_F_ALLOC	0x01U
/* NEW at 2.0: tags a packet as eligible for the ctab fast path (see
 * the "2.0 changes" note above) -- unconditionally set alongside
 * PACKET_F_ALLOC by _sceRpcGetPacket, so it's really a version marker
 * more than a real per-packet flag. */
#define PACKET_F_CTAB	0x04U

/* system function codes for the RPC layer's own SIF commands; 0xb is
 * not used by anything in this object */
#define SIF_CMDC_RPC_END	(SIF_CMDI_SYSTEM | 0x00000008)
#define SIF_CMDC_RPC_BIND	(SIF_CMDI_SYSTEM | 0x00000009)
#define SIF_CMDC_RPC_CALL	(SIF_CMDI_SYSTEM | 0x0000000a)
#define SIF_CMDC_RPC_RDATA	(SIF_CMDI_SYSTEM | 0x0000000c)

typedef struct {
	sceSifCmdHdr	hdr;
	int		recid;
	void		*pktaddr;
	int		rpcid;
} _RpcPktHdr;

typedef struct {
	sceSifCmdHdr	hdr;
	int		recid;
	void		*pktaddr;
	int		rpcid;
	sceSifClientData *cd;
	int		sid;
} _BindPkt;

typedef struct {
	sceSifCmdHdr	hdr;
	int		recid;
	void		*pktaddr;
	int		rpcid;
	sceSifClientData *cd;
	int		rpcnum;
	int		sendsize;
	void		*recvbuf;
	int		recvsize;
	int		rmode;
	sceSifServeData	*sd;
} _CallPkt;

typedef struct {
	sceSifCmdHdr	hdr;
	int		recid;
	void		*pktaddr;
	int		rpcid;
	sceSifReceiveData *recvbuf;
	void		*src;
	void		*dest;
	int		size;
} _OtherDataPkt;

typedef struct {
	sceSifCmdHdr	hdr;
	int		recid;
	void		*pktaddr;
	int		rpcid;
	sceSifClientData *cd;
	unsigned int	cid;
	sceSifServeData	*sd;
	void		*buf;
	void		*cbuf;
} _RendPkt;

typedef struct {
	int	pid;
	void	*pkttab;	/* uncached _packet_buffer */
	int	pkttablen;
	void	*unused1;
	int	unused2;
	void	*rdatatab;	/* uncached _free_buffer */
	int	rdatatablen;
	void	*ctab;		/* uncached _free_buffer2 -- NEW at 2.0 */
	int	ctablen;	/* NEW at 2.0 */
	int	rdataidx;
	sceSifQueueData *actq;
} _RpcData;

static int _sceSifInitCheck = 0;
static char _packet_buffer[32 * RPC_PACKET_SIZE];
static char _free_buffer[32 * RPC_PACKET_SIZE];
static char _free_buffer2[32 * RPC_PACKET_SIZE];
static _RpcData _data_table;

static void _request_end(void *packet, void *data);
static void _request_bind(void *packet, void *data);
static void _request_call(void *packet, void *data);
static void _request_rdata(void *packet, void *data);

/* ------------------------------------------------------------------ *
 * packet allocation
 * ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ *
 * init/exit
 * ------------------------------------------------------------------ */

void
sceSifInitRpc(uint32_t mode)
{
	DIntr();

	if (_sceSifInitCheck) {
		EIntr();
		return;
	}
	_sceSifInitCheck = 1;

	sceSifInitCmd();

	EIntr();

	DIntr();

	_data_table.pid = 1;
	_data_table.pkttab = UNCACHED(_packet_buffer);
	_data_table.pkttablen = 32;
	_data_table.unused1 = 0;
	_data_table.unused2 = 0;
	_data_table.rdatatab = UNCACHED(_free_buffer);
	_data_table.rdatatablen = 32;
	_data_table.ctab = UNCACHED(_free_buffer2);
	_data_table.ctablen = 32;
	_data_table.rdataidx = 0;

	sceSifAddCmdHandler(SIF_CMDC_RPC_END, _request_end, &_data_table);
	sceSifAddCmdHandler(SIF_CMDC_RPC_BIND, _request_bind, &_data_table);
	sceSifAddCmdHandler(SIF_CMDC_RPC_CALL, _request_call, &_data_table);
	sceSifAddCmdHandler(SIF_CMDC_RPC_RDATA, _request_rdata, &_data_table);

	EIntr();

	/* 2.0: a proper IOP-side latch (SIF_SYSREG_RPCINIT) short-circuits
	 * the whole announce+wait below when the IOP's RPC layer is
	 * already up from an earlier sceSifInitRpc() -- 1.0 has no such
	 * check and always re-announces. */
	if (sceSifGetReg(SIF_SYSREG_RPCINIT))
		return;

	/* Announce readiness with a SIF_CMDC_INIT_CMD packet (opt=1,
	 * distinguishing "RPC layer is up" from sceSifInitCmd's own use of
	 * the same command with opt=0), then wait for the IOP's RPC layer
	 * to reciprocate via softreg[0] -- 1.0 abuses SET_SREG for the
	 * announce instead, no dedicated command.  Reuses _packet_buffer's
	 * second slot as scratch (cached address) -- no RPCs are live yet
	 * at this point in init, the same trick 1.0's fast-reinit path
	 * already uses on _packet_buffer itself. */
	{
		sceSifCmdHdr *packet = (sceSifCmdHdr *)(_packet_buffer + RPC_PACKET_SIZE);

		packet->opt = 1;
		sceSifSendCmd(SIF_CMDC_INIT_CMD, packet, sizeof *packet, 0, 0, 0);
	}
	while (!sceSifGetSreg(0))
		;
	sceSifSetReg(SIF_SYSREG_RPCINIT, 1);
}

/* NEW at 2.0 -- 1.0's sifrpc.o has no sceSifExitRpc at all (confirmed:
 * absent from its symbol table).  Added here rather than as a separate
 * shim (unlike klibinfo20.c's __ps2_klibinfo__) because it genuinely
 * needs this file's own _sceSifInitCheck flag, which iopreset.c's
 * sceSifRebootIop calls this to reset before triggering a reboot; no
 * other function in this file changes shape or byte-parity score. */
void
sceSifExitRpc(void)
{
	sceSifExitCmd();
	_sceSifInitCheck = 0;
}

/* Client-side allocator: scan a table of RPC_PACKET_SIZE slots for one
 * whose rec_id doesn't have PACKET_F_ALLOC set, claim it, and stamp in
 * a fresh pid.  2.0 drops 1.0's second-table fallback scan (unused1/
 * unused2 never pointed anywhere real in 1.0 either -- see the struct
 * comment above) and, on finding a free slot, stamps recid with the
 * slot's own index (upper 16 bits) plus PACKET_F_CTAB in place of 1.0's
 * plain `|= PACKET_F_ALLOC' -- see the "2.0 changes" note at the top of
 * this file for what reads that index back out. */
static void *
_sceRpcGetPacket(_RpcData *rd)
{
	_RpcPktHdr *pkt;
	int len, i;

	do {
		__asm__ volatile("di\n\tsync.p" ::: "memory");
	} while (_fs_eie());

	len = rd->pkttablen;
	if (len > 0) {
		pkt = rd->pkttab;
		for (i = 0; i < len; i++, pkt = (_RpcPktHdr *)((char *)pkt + RPC_PACKET_SIZE)) {
			if (!(pkt->recid & PACKET_F_ALLOC)) {
				int pid = rd->pid;

				pkt->recid = (i << 16) | PACKET_F_CTAB | PACKET_F_ALLOC;
				if (pid) {
					rd->pid = pid + 1;
				} else {
					rd->pid = pid + 2;
					pid = 1;
				}
				pkt->rpcid = pid;
				pkt->pktaddr = pkt;
				__asm__ volatile("ei" ::: "memory");
				return pkt;
			}
		}
	}

	__asm__ volatile("ei" ::: "memory");
	return 0;
}

static void
_sceRpcFreePacket(void *packet)
{
	_RpcPktHdr *pkt = packet;

	pkt->recid &= ~PACKET_F_ALLOC;
	pkt->rpcid = 0;
}

/* Server-side allocator: a plain ring buffer, no free/busy tracking --
 * the caller is trusted to be done with a slot 32 allocations later. */
static void *
_sceRpcGetFPacket(_RpcData *rd)
{
	int idx = rd->rdataidx % rd->rdatatablen;

	rd->rdataidx = idx + 1;
	return (char *)rd->rdatatab + idx * RPC_PACKET_SIZE;
}

/* NEW at 2.0: a per-client-slot counterpart to _sceRpcGetFPacket, used
 * for CALL responses (see sceSifExecRequest) so a response goes to the
 * slot matching the client's own request-packet index instead of
 * always cycling through the shared ctab ring -- falls back to the
 * original allocator when the index is invalid or out of range. */
static void *
_sceRpcGetFPacket2(_RpcData *rd, int idx)
{
	if (idx < 0 || idx >= rd->ctablen)
		return _sceRpcGetFPacket(rd);
	return (char *)rd->ctab + idx * RPC_PACKET_SIZE;
}

/* ------------------------------------------------------------------ *
 * command handlers -- registered on sceSifInitCmd's DMAC5 interrupt
 * dispatch, run in interrupt context
 * ------------------------------------------------------------------ */

/* Command 0x80000008: the IOP telling us an RPC finished (bind, call,
 * or rdata all complete through here). */
static void
_request_end(void *packet, void *data)
{
	_RendPkt *request = packet;
	sceSifClientData *cd;

	(void)data;

	/* The reference compiles this as a balanced case tree (== CALL,
	 * > CALL -> default, == BIND) with every arm loading cd
	 * separately and laid out after the tests -- a switch, from a
	 * compiler build whose case-tree threshold covers 2 cases;
	 * neither available 2.9-ee binary trees it (both emit the
	 * sequential compares below), an accepted vintage residual. */
	switch (request->cid) {
	case SIF_CMDC_RPC_CALL:
		cd = request->cd;
		if (cd->func)
			cd->func(cd->para);
		break;
	case SIF_CMDC_RPC_BIND:
		cd = request->cd;
		cd->serve = request->sd;
		cd->buff = request->buf;
		cd->gp = request->cbuf;
		break;
	default:
		cd = request->cd;
		break;
	}

	if (cd->rpcd.sema_id >= 0)
		iSignalSema(cd->rpcd.sema_id);

	_sceRpcFreePacket(cd->rpcd.paddr);
	cd->rpcd.paddr = 0;
}

/* Command 0x8000000c: an EE-side sceSifGetOtherData's request -- just
 * echoes the transfer straight back via SIF_CMDC_RPC_END, no server
 * lookup needed. */
static void
_request_rdata(void *packet, void *data)
{
	_OtherDataPkt *rdata = packet;
	_RendPkt *rend = _sceRpcGetFPacket(data);

	rend->pktaddr = rdata->pktaddr;
	rend->cd = (sceSifClientData *)rdata->recvbuf;
	rend->cid = SIF_CMDC_RPC_RDATA;

	isceSifSendCmd(SIF_CMDC_RPC_END, rend, RPC_PACKET_SIZE, rdata->src,
	    rdata->dest, rdata->size);
}

int
sceSifGetOtherData(sceSifReceiveData *rd, void *src, void *dest, int size, uint32_t mode)
{
	_OtherDataPkt *other;

	other = _sceRpcGetPacket(&_data_table);
	if (!other)
		return -1;

	rd->rpcd.paddr = other;
	rd->rpcd.pid = other->rpcid;
	other->src = src;
	other->dest = dest;
	other->size = size;
	other->pktaddr = other;
	other->recvbuf = rd;

	if (!(mode & SIF_RPCM_NOWAIT)) {
		struct SemaParam sp;

		sp.maxCount = 1;
		sp.initCount = 0;
		rd->rpcd.sema_id = CreateSema(&sp);
		if (rd->rpcd.sema_id < 0) {
			_sceRpcFreePacket(other);
			return -3;
		}
		if (!sceSifSendCmd(SIF_CMDC_RPC_RDATA, other, RPC_PACKET_SIZE, 0, 0, 0)) {
			_sceRpcFreePacket(other);
			DeleteSema(rd->rpcd.sema_id);
			return -2;
		}
	} else {
		rd->rpcd.sema_id = -1;
		if (!sceSifSendCmd(SIF_CMDC_RPC_RDATA, other, RPC_PACKET_SIZE, 0, 0, 0)) {
			_sceRpcFreePacket(other);
			return -2;
		}
		return 0;
	}

	WaitSema(rd->rpcd.sema_id);
	DeleteSema(rd->rpcd.sema_id);
	return 0;
}

static sceSifServeData *
_search_svdata(unsigned int sid, _RpcData *rd)
{
	sceSifQueueData *queue = rd->actq;
	sceSifServeData *sd;

	while (queue) {
		sd = queue->link;
		while (sd) {
			if (sd->command == sid)
				return sd;
			sd = sd->link;
		}
		queue = queue->next;
	}
	return 0;
}

/* Command 0x80000009: an EE-side sceSifBindRpc's request, answered by
 * looking up the server registered for `sid' (if any) and echoing its
 * buffers back. */
static void
_request_bind(void *packet, void *data)
{
	_BindPkt *bind = packet;
	_RendPkt *rend = _sceRpcGetFPacket(data);
	sceSifServeData *sd;

	rend->pktaddr = bind->pktaddr;
	rend->cd = bind->cd;
	rend->cid = SIF_CMDC_RPC_BIND;

	sd = _search_svdata(bind->sid, data);
	if (!sd) {
		rend->sd = 0;
		rend->buf = 0;
		rend->cbuf = 0;
	} else {
		rend->sd = sd;
		rend->buf = sd->buff;
		rend->cbuf = sd->cbuff;
	}

	isceSifSendCmd(SIF_CMDC_RPC_END, rend, RPC_PACKET_SIZE, 0, 0, 0);
}

/* ------------------------------------------------------------------ *
 * client API
 * ------------------------------------------------------------------ */

int
sceSifBindRpc(sceSifClientData *cd, uint32_t sid, uint32_t mode)
{
	_BindPkt *bind;

	cd->command = 0;
	bind = _sceRpcGetPacket(&_data_table);
	cd->serve = 0;
	if (!bind)
		return -1;

	cd->rpcd.paddr = bind;
	cd->rpcd.pid = bind->rpcid;
	bind->sid = sid;
	bind->pktaddr = bind;
	bind->cd = cd;

	if (!(mode & SIF_RPCM_NOWAIT)) {
		struct SemaParam sp;

		sp.maxCount = 1;
		sp.initCount = 0;
		cd->rpcd.sema_id = CreateSema(&sp);
		if (cd->rpcd.sema_id < 0) {
			_sceRpcFreePacket(bind);
			return -3;
		}
		if (!sceSifSendCmd(SIF_CMDC_RPC_BIND, bind, RPC_PACKET_SIZE, 0, 0, 0)) {
			_sceRpcFreePacket(bind);
			DeleteSema(cd->rpcd.sema_id);
			return -2;
		}
	} else {
		cd->rpcd.sema_id = -1;
		if (!sceSifSendCmd(SIF_CMDC_RPC_BIND, bind, RPC_PACKET_SIZE, 0, 0, 0)) {
			_sceRpcFreePacket(bind);
			return -2;
		}
		return 0;
	}

	WaitSema(cd->rpcd.sema_id);
	DeleteSema(cd->rpcd.sema_id);
	return 0;
}

/* Command 0x8000000a: an EE-side sceSifCallRpc's request -- queue it on
 * the bound server's data queue and wake the server thread, if it's not
 * already busy with a previous request. */
static void
_request_call(void *packet, void *data)
{
	_CallPkt *request = packet;
	sceSifServeData *sd = request->sd;
	sceSifQueueData *base = sd->base;

	(void)data;

	if (base->start)
		base->end->next = sd;
	else
		base->start = sd;
	base->end = sd;

	sd->paddr = request->pktaddr;
	sd->client = request->cd;
	sd->fno = request->rpcnum;
	sd->size = request->sendsize;
	sd->receive = request->recvbuf;
	sd->rsize = request->recvsize;
	sd->rmode = request->rmode;
	sd->rid = request->recid;

	if (base->key < 0 || base->active != 0)
		return;

	iWakeupThread(base->key);
}

int
sceSifCallRpc(sceSifClientData *cd, uint32_t rpc_number, uint32_t mode,
    void *sendbuf, int ssize, void *recvbuf, int rsize,
    sceSifEndFunc end_function, void *end_param)
{
	_CallPkt *call;

	call = _sceRpcGetPacket(&_data_table);
	if (!call)
		return -1;

	cd->para = end_param;
	cd->rpcd.paddr = call;
	cd->rpcd.pid = call->rpcid;
	cd->func = end_function;

	call->rpcnum = rpc_number;
	call->sendsize = ssize;
	call->recvbuf = recvbuf;
	call->recvsize = rsize;
	call->pktaddr = call;
	call->cd = cd;
	call->sd = cd->serve;

	if (!(mode & SIF_RPCM_NOWBDC)) {
		if (sendbuf == recvbuf) {
			sceSifWriteBackDCache(sendbuf, ssize < rsize ? ssize : rsize);
		} else {
			if (ssize > 0)
				sceSifWriteBackDCache(sendbuf, ssize);
			if (rsize > 0)
				sceSifWriteBackDCache(recvbuf, rsize);
		}
	}

	if (mode & SIF_RPCM_NOWAIT) {
		call->rmode = end_function ? 1 : 0;
		cd->rpcd.sema_id = -1;
		if (!sceSifSendCmd(SIF_CMDC_RPC_CALL, call, RPC_PACKET_SIZE, sendbuf, cd->buff, ssize)) {
			_sceRpcFreePacket(call);
			return -2;
		}
		return 0;
	}

	{
		struct SemaParam sp;

		sp.maxCount = 1;
		sp.initCount = 0;
		cd->rpcd.sema_id = CreateSema(&sp);
		if (cd->rpcd.sema_id < 0) {
			_sceRpcFreePacket(call);
			return -3;
		}
	}
	call->rmode = 1;
	if (!sceSifSendCmd(SIF_CMDC_RPC_CALL, call, RPC_PACKET_SIZE, sendbuf, cd->buff, ssize)) {
		_sceRpcFreePacket(call);
		DeleteSema(cd->rpcd.sema_id);
		return -2;
	}

	WaitSema(cd->rpcd.sema_id);
	DeleteSema(cd->rpcd.sema_id);
	return 0;
}

int
sceSifCheckStatRpc(sceSifRpcData *cd)
{
	_RpcPktHdr *packet = cd->paddr;

	if (!packet || cd->pid != (uint32_t)packet->rpcid ||
	    !(packet->recid & PACKET_F_ALLOC))
		return 0;
	return 1;
}

/* ------------------------------------------------------------------ *
 * server API
 * ------------------------------------------------------------------ */

void
sceSifSetRpcQueue(sceSifQueueData *qd, int tid)
{
	sceSifQueueData *queue;

	DIntr();

	qd->key = tid;
	qd->active = 0;
	qd->link = 0;
	qd->start = 0;
	qd->end = 0;
	qd->next = 0;

	if (_data_table.actq == 0) {
		_data_table.actq = qd;
	} else {
		queue = _data_table.actq;
		while (queue->next)
			queue = queue->next;
		queue->next = qd;
	}

	EIntr();
}

void
sceSifRegisterRpc(sceSifServeData *sd, uint32_t sid, sceSifRpcFunc func,
    void *buf, sceSifRpcFunc cfunc, void *cbuf, sceSifQueueData *qd)
{
	sceSifServeData *server;

	DIntr();

	sd->next = 0;
	sd->link = 0;
	sd->command = sid;
	sd->func = func;
	sd->buff = buf;
	sd->cfunc = cfunc;
	sd->cbuff = cbuf;
	sd->base = qd;

	server = qd->link;
	if (server) {
		while (server->link)
			server = server->link;
		server->link = sd;
	} else {
		qd->link = sd;
	}

	EIntr();
}

/* NEW at 2.0 -- absent from 1.0's symbol table entirely.  A plain
 * unlink-by-value scan, corroborated against ps2sdk's independent
 * sceSifRemoveRpc (same algorithm and return value, its own server
 * cursor). */
sceSifServeData *
sceSifRemoveRpc(sceSifServeData *sd, sceSifQueueData *qd)
{
	sceSifServeData *server;

	DIntr();

	server = qd->link;
	if (server == sd) {
		qd->link = server->link;
	} else {
		while (server != 0) {
			if (server->link == sd) {
				server->link = sd->link;
				break;
			}
			server = server->link;
		}
	}

	EIntr();
	return server;
}

/* NEW at 2.0, alongside sceSifRemoveRpc -- same unlink-by-value shape,
 * over _data_table.actq instead of a server chain. */
sceSifQueueData *
sceSifRemoveRpcQueue(sceSifQueueData *qd)
{
	sceSifQueueData *queue;

	DIntr();

	queue = _data_table.actq;
	if (queue == qd) {
		_data_table.actq = queue->next;
	} else {
		while (queue != 0) {
			if (queue->next == qd) {
				queue->next = qd->next;
				break;
			}
			queue = queue->next;
		}
	}

	EIntr();
	return queue;
}

sceSifServeData *
sceSifGetNextRequest(sceSifQueueData *qd)
{
	sceSifServeData *sd;

	DIntr();

	sd = qd->start;
	if (!sd) {
		qd->active = 0;
	} else {
		qd->active = 1;
		qd->start = sd->next;
	}

	EIntr();

	return sd;
}

/* rmode!=0 (blocking calls, and NOWAIT calls with an end_function) go
 * through the full command dispatch so _request_end can wake the
 * caller or invoke the callback.  rmode==0 (NOWAIT with no end_function
 * -- nobody is listening for SIF_CMD_RPC_END) skips straight to a raw
 * DMA of the result data, no retry if it doesn't queue immediately. */
void
sceSifExecRequest(sceSifServeData *sd)
{
	void *rec;
	int rsize = 0;
	_RendPkt *rend;

	rec = sd->func(sd->fno, sd->buff, sd->size);
	if (rec)
		rsize = sd->rsize;

	if (sd->size > 0)
		sceSifWriteBackDCache(sd->buff, sd->size);
	if (rsize > 0)
		sceSifWriteBackDCache(rec, rsize);

	/* NEW at 2.0: this whole allocation choice is now a critical
	 * section (1.0 leaves _sceRpcGetFPacket's ring-cursor update
	 * unprotected here, racing against _request_bind/_request_rdata
	 * calling it from DMAC5 interrupt context).  sd->rid still holds
	 * the client's packed slot index at this point -- see
	 * _request_call and the "2.0 changes" note at the top of this
	 * file -- before being overwritten below with the real DMA/send
	 * id. */
	DIntr();

	if (sd->rid & PACKET_F_CTAB)
		rend = _sceRpcGetFPacket2(&_data_table, (int)(sd->rid >> 16));
	else
		rend = _sceRpcGetFPacket(&_data_table);

	EIntr();

	rend->cd = sd->client;
	rend->cid = SIF_CMDC_RPC_CALL;

	/* 2.4: both send paths RETRY until the packet actually queues (the
	 * send id is discarded -- nothing stores sd->rid any more), the DMA
	 * path with the same 0x100000 delay-spin _lf_bind uses. */
	if (sd->rmode) {
		while (sceSifSendCmd(SIF_CMDC_RPC_END, rend, RPC_PACKET_SIZE,
		    rec, sd->receive, rsize) == 0)
			;
		return;
	}

	rend->rpcid = 0;
	rend->recid = 0;
	{
		sceSifDmaData dmat[2];
		int n = 0;
		int j, r;

		if (rsize > 0) {
			dmat[n].data = (unsigned int)rec;
			dmat[n].addr = (unsigned int)sd->receive;
			dmat[n].size = rsize;
			dmat[n].mode = 0;
			n++;
		}
		dmat[n].data = (unsigned int)rend;
		dmat[n].addr = (unsigned int)sd->paddr;
		dmat[n].size = RPC_PACKET_SIZE;
		dmat[n].mode = 0;
		n++;

		do {
			r = sceSifSetDma(dmat, n);
			if (r == 0) {
				j = 0x100000;
				do {
					j--;
				} while (j != -1);
			}
		} while (r == 0);
	}
}

void
sceSifRpcLoop(sceSifQueueData *qd)
{
	sceSifServeData *sd;

	while (1) {
		while ((sd = sceSifGetNextRequest(qd)))
			sceSifExecRequest(sd);
		SleepThread();
	}
}
