/* sifrpc.c -- EE-side RPC over the SIF command layer.
 *
 * 1.0's _data_table (the `struct rpc_data' analogue) is a 9-word struct:
 *   [0] pid                       [1] uncached pkt table (_packet_buffer)
 *   [2] pkt table slot count      [3] unused1 (always 0 -- see below)
 *   [4] unused2 (always 0)        [5] uncached rdata table (_free_buffer)
 *   [6] rdata table slot count    [7] rdata table ring cursor
 *   [8] active server-queue list head
 * Cross-checked against ps2sdk's independently-written ee/kernel/src/
 * sifrpc.c, whose `struct rpc_data' has the *same* 9 fields in the same
 * order, plus two more (client_table/client_table_len) spliced in
 * between the rdata fields and the ring cursor -- ps2sdk's own comment
 * calls its matching pair "unused1"/"unused2", so 1.0 evidently predates
 * that addition and never uses them (confirmed: sceSifInitRpc leaves
 * both zeroed, and _sceRpcGetPacket's second allocation phase that reads
 * them is dead code in 1.0, since the table it would scan never gets a
 * pointer or a nonzero length).
 *
 * Synchronization is thread-based, not semaphore-based: sifrpc.o imports
 * GetThreadId/SleepThread/iWakeupThread but neither CreateSema, WaitSema
 * nor iSignalSema -- confirmed by their total absence from the reference
 * object's relocation table.  This is a real 1.0-vs-later difference
 * from ps2sdk (which blocks on an ee_sema_t); freesce's own sifrpc.h
 * already anticipated this correctly (sceSifRpcData has a `tid' field
 * where ps2sdk's SifRpcHeader_t has `sema_id').
 *
 * There is only one allocation pool for client-side request packets
 * (_packet_buffer, 32 slots of 64 bytes each, tagged free/allocated via
 * a bit in each slot's rec_id word) and one ring buffer for server-side
 * response packets (_free_buffer, same size) -- not three tables like a
 * later SDK's pkt_table/rdata_table/client_table, consistent with the
 * unused1/unused2 finding above.
 *
 * Reconstructed from SCE's 1.0 sifrpc.o (DTL-S12000).
 */
#include "libkernl.h"
#include "eekernel.h"
#include <sif.h>
#include <sifcmd.h>
#include <sifrpc.h>

#define UNCACHED(p)	((void *)((int)(p) | 0x20000000))

#define RPC_PACKET_SIZE	64
#define PACKET_F_ALLOC	0x01U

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
	int	rdataidx;
	sceSifQueueData *actq;
} _RpcData;

static int _sceSifInitCheck = 0;
static char _packet_buffer[32 * RPC_PACKET_SIZE];
static char _free_buffer[32 * RPC_PACKET_SIZE];
static _RpcData _data_table;

static void _request_end(void *packet, void *data);
static void _request_bind(void *packet, void *data);
static void _request_call(void *packet, void *data);
static void _request_rdata(void *packet, void *data);

/* ------------------------------------------------------------------ *
 * packet allocation
 * ------------------------------------------------------------------ */

/* Client-side allocator: scan a table of RPC_PACKET_SIZE slots for one
 * whose rec_id doesn't have PACKET_F_ALLOC set, claim it, and stamp in
 * a fresh pid.  Tries _data_table.pkttab first, then a second table
 * (unused1/unused2) that 1.0 never actually points anywhere -- see the
 * comment at the top of this file. */
static void *
_sceRpcGetPacket(_RpcData *rd)
{
	_RpcPktHdr *pkt;
	int len, i;

	__asm__ __volatile__("di");

	len = rd->pkttablen;
	if (len > 0) {
		pkt = rd->pkttab;
		for (i = 0; i < len; i++, pkt = (_RpcPktHdr *)((char *)pkt + RPC_PACKET_SIZE)) {
			if (!(pkt->recid & PACKET_F_ALLOC)) {
				int pid = rd->pid;

				pkt->recid |= PACKET_F_ALLOC;
				if (pid) {
					rd->pid = pid + 1;
				} else {
					rd->pid = pid + 2;
					pid = 1;
				}
				pkt->rpcid = pid;
				pkt->pktaddr = pkt;
				__asm__ __volatile__("ei");
				return pkt;
			}
		}
	}

	len = rd->unused2;
	if (len > 0) {
		pkt = (_RpcPktHdr *)rd->unused1;
		for (i = 0; i < len; i++, pkt = (_RpcPktHdr *)((char *)pkt + RPC_PACKET_SIZE)) {
			if (!(pkt->recid & PACKET_F_ALLOC)) {
				int pid = rd->pid;

				pkt->recid |= PACKET_F_ALLOC;
				if (pid) {
					rd->pid = pid + 1;
				} else {
					rd->pid = pid + 2;
					pid = 1;
				}
				pkt->rpcid = pid;
				pkt->pktaddr = pkt;
				__asm__ __volatile__("ei");
				return pkt;
			}
		}
	}

	__asm__ __volatile__("ei");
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

/* ------------------------------------------------------------------ *
 * init/exit
 * ------------------------------------------------------------------ */

void
sceSifInitRpc(uint32_t mode)
{
	if (_sceSifInitCheck)
		return;
	_sceSifInitCheck = 1;

	sceSifInitCmd();

	__asm__ __volatile__("di");

	_data_table.pid = 1;
	_data_table.pkttab = UNCACHED(_packet_buffer);
	_data_table.pkttablen = 32;
	_data_table.unused1 = 0;
	_data_table.unused2 = 0;
	_data_table.rdatatab = UNCACHED(_free_buffer);
	_data_table.rdatatablen = 32;
	_data_table.rdataidx = 0;

	sceSifAddCmdHandler(SIF_CMDC_RPC_END, _request_end, &_data_table);
	sceSifAddCmdHandler(SIF_CMDC_RPC_BIND, _request_bind, &_data_table);
	sceSifAddCmdHandler(SIF_CMDC_RPC_CALL, _request_call, &_data_table);
	sceSifAddCmdHandler(SIF_CMDC_RPC_RDATA, _request_rdata, &_data_table);

	__asm__ __volatile__("ei");

	/* Announce readiness by (ab)using the existing SET_SREG system
	 * command to set our softreg[0] to 1, then wait for the IOP's
	 * RPC layer to reciprocate the same way -- no dedicated
	 * handshake command, unlike sceSifInitCmd's own IOP exchange.
	 * Reuses _packet_buffer itself for the packet, the same trick
	 * sceSifInitCmd's own fast-reinit path uses -- no RPCs are live
	 * yet at this point in init, so slot 0 is free to borrow. */
	{
		sceSifCmdSRData *packet = (sceSifCmdSRData *)_packet_buffer;

		packet->rno = 0;
		packet->value = 1;
		sceSifSendCmd(SIF_CMDC_SET_SREG, packet, sizeof *packet, 0, 0, 0);
	}
	while (!sceSifGetSreg(0))
		;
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

	if (request->cid == SIF_CMDC_RPC_CALL) {
		cd = request->cd;
		if (cd->func)
			cd->func(cd->para);
	} else if (request->cid == SIF_CMDC_RPC_BIND) {
		cd = request->cd;
		cd->serve = request->sd;
		cd->buff = request->buf;
		cd->gp = request->cbuf;
	} else {
		cd = request->cd;
	}

	if (cd->rpcd.tid >= 0)
		iWakeupThread(cd->rpcd.tid);

	_sceRpcFreePacket(cd->rpcd.paddr);
	cd->rpcd.paddr = 0;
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

	if (base->key < 0 || base->active != 0)
		return;

	iWakeupThread(base->key);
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
		cd->rpcd.tid = GetThreadId();
		if (!sceSifSendCmd(SIF_CMDC_RPC_BIND, bind, RPC_PACKET_SIZE, 0, 0, 0))
			return -2;
	} else {
		cd->rpcd.tid = -1;
		if (!sceSifSendCmd(SIF_CMDC_RPC_BIND, bind, RPC_PACKET_SIZE, 0, 0, 0))
			return -2;
		return 0;
	}

	SleepThread();
	return 0;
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
	other->recvbuf = rd;

	if (!(mode & SIF_RPCM_NOWAIT)) {
		rd->rpcd.tid = GetThreadId();
		if (!sceSifSendCmd(SIF_CMDC_RPC_RDATA, other, RPC_PACKET_SIZE, 0, 0, 0))
			return -2;
	} else {
		rd->rpcd.tid = -1;
		if (!sceSifSendCmd(SIF_CMDC_RPC_RDATA, other, RPC_PACKET_SIZE, 0, 0, 0))
			return -2;
		return 0;
	}

	SleepThread();
	return 0;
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
		if (ssize > 0)
			sceSifWriteBackDCache(sendbuf, ssize);
		if (rsize > 0 && sendbuf != recvbuf)
			sceSifWriteBackDCache(recvbuf, rsize);
	}

	if (mode & SIF_RPCM_NOWAIT) {
		call->rmode = end_function ? 1 : 0;
		cd->rpcd.tid = -1;
		if (!sceSifSendCmd(SIF_CMDC_RPC_CALL, call, RPC_PACKET_SIZE, sendbuf, cd->buff, ssize))
			return -2;
		return 0;
	}

	call->rmode = cd->rpcd.tid = GetThreadId();
	if (!sceSifSendCmd(SIF_CMDC_RPC_CALL, call, RPC_PACKET_SIZE, sendbuf, cd->buff, ssize))
		return -2;

	SleepThread();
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

	__asm__ __volatile__("di");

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

	__asm__ __volatile__("ei");
}

void
sceSifRegisterRpc(sceSifServeData *sd, uint32_t sid, sceSifRpcFunc func,
    void *buf, sceSifRpcFunc cfunc, void *cbuf, sceSifQueueData *qd)
{
	sceSifServeData *server;

	__asm__ __volatile__("di");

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

	__asm__ __volatile__("ei");
}

sceSifServeData *
sceSifGetNextRequest(sceSifQueueData *qd)
{
	sceSifServeData *sd;

	__asm__ __volatile__("di");

	sd = qd->start;
	if (!sd) {
		qd->active = 0;
	} else {
		qd->active = 1;
		qd->start = sd->next;
	}

	__asm__ __volatile__("ei");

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

	rend = _sceRpcGetFPacket(&_data_table);
	rend->cd = sd->client;
	rend->cid = SIF_CMDC_RPC_CALL;

	if (sd->rmode) {
		sd->rid = sceSifSendCmd(SIF_CMDC_RPC_END, rend, RPC_PACKET_SIZE,
		    rec, sd->receive, rsize);
		return;
	}

	rend->rpcid = 0;
	rend->recid = 0;
	{
		sceSifDmaData dmat[2];
		int n = 0;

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

		sd->rid = sceSifSetDma(dmat, n);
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
