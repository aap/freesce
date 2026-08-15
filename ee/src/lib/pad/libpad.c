/*
 * libpad - reverse engineered from scelibs/libpad.o ("PsIIlibpad  3020").
 *
 * Object layout to compare against, for reference:
 *
 *   .data    __ps2_libinfo__ @0x00 (16), isInit @0x10, isWarning @0x14,
 *            cbfunc @0x18, FlushRate @0x1c, PadStateStr @0x20 (8 ptrs),
 *            ReqStateStr @0x40 (3 ptrs)
 *   .rodata  "libpad: Module version mismatch " @0x00,
 *            "[libpad.a = %d.%d, padman.irx = %d.%d]\n" @0x28,
 *            "libpad: sceSifSetDma faild\n" @0x50,
 *            "libpad: buffer addr is not 64 byte align. %08x\n" @0x70,
 *            "libpad: pad port is already open [%d][%d]\n" @0xa0,
 *            state strings ERROR/STABLE/EXECCMD/FINDCTP1/DISCONNECT,
 *            reqstate strings BUSY/FAILED/COMPLETE
 *   .bss     padsif @0x00 (2 sceSifClientData), PadInfo @0x50 (2 ports of
 *            4 28-byte slot heads), dma_iop_data @0x140 (2x4x32),
 *            buffer @0x240 (128), Cb_Gp @0x2c0
 *   .text    scePadInit, _pad_intr_hdr, scePadInit2, scePadEnd, _send_to_iop,
 *            scePadPortOpen, scePadPortClose, scePadGetDmaStr,
 *            scePadGetFrameCount, scePadRead, scePadGetState,
 *            scePadStateIntToStr, scePadSetReqState, scePadGetReqState,
 *            scePadReqIntToStr, scePadInfoAct, scePadInfoComb,
 *            scePadInfoMode, scePadSetMainMode, scePadSetActDirect,
 *            scePadSetActAlign, scePadGetButtonMask, scePadSetButtonInfo,
 *            scePadInfoPressMode, scePadEnterPressMode, scePadExitPressMode,
 *            scePadSetVrefParam, scePadGetPortMax, scePadGetSlotMax,
 *            scePadGetModVersion, scePadSetWarningLevel,
 *            scePadSetDmaCallback, scePadSetFlushRate
 *
 * The padman DMA's one 128-byte pad_data record per slot per frame into the
 * user's 256-byte buffer, alternating between the two halves, and signals
 * each frame with a SIF CMD (0x80000019) interrupt whose 32-byte packet
 * carries the frame number at word 3.  A record's own frame count sits at
 * +0x58, so the EE picks the newer half by comparing the two counts.
 *
 * scePadInitGun/scePadEndGun are declared by the SDK's libpad.h but are not
 * in this libpad.a (3.0.3) either, so the reimplementation does not provide
 * them.
 */

#include <eekernel.h>
#include <libpad.h>
#include <string.h>

/*
 * SIF RPC client data.  The layout differs between the two toolchains this
 * library builds for: the SDK's sceSifClientData carries the server pointer
 * at offset 36, ps2dev's SifRpcClientData_t at offset 52.  Only the bind
 * retry loops look at the struct, through PAD_SERVER().
 */
#ifdef __ee__
#include <sifrpc.h>	/* sceSifClientData, sceSifBindRpc, sceSifCallRpc */
#include <sifcmd.h>	/* sceSifAddCmdHandler, sceSifRemoveCmdHandler */
#include <sif.h>	/* sceSifDmaData, sceSifSetDma, sceSifDmaStat */
typedef sceSifClientData pad_sifclient;
#define PAD_SERVER(cd)		((cd)->serve)
#define PAD_ADDHANDLER(id,f)	sceSifAddCmdHandler((id), (sceSifCmdHandler)(f), (void *)0)
#define PAD_SETDMA(xfer)	sceSifSetDma((sceSifDmaData *)(xfer), 1)
#else
#define _EE 1			/* ps2sdk's tamtypes.h insists on it */
#include <tamtypes.h>	/* ps2sdk headers assume it */
#include <sifrpc.h>	/* freesce's: sceSifClientData, SCE layout -- this
			 * ps2sdk's client matches it and libkernel exports
			 * the sceSif* symbols */
#include <sifcmd.h>	/* sceSifAddCmdHandler, sceSifRemoveCmdHandler */
#include <sifdma.h>	/* SifDmaTransfer_t, sceSifSetDma, sceSifDmaStat */
#include <stdio.h>	/* printf, which plays scePrintf below */
#define scePrintf printf	/* ps2sdk has no scePrintf symbol */
typedef sceSifClientData pad_sifclient;
#define PAD_SERVER(cd)		((cd)->serve)
#define PAD_ADDHANDLER(id,f)	sceSifAddCmdHandler((id), (void *)(f), 0)
#define PAD_SETDMA(xfer)	sceSifSetDma((SifDmaTransfer_t *)(xfer), 1)
#endif

/*
 * The SIF DMA transfer descriptor.  The SDK's sceSifDmaData {data, addr,
 * size, mode} and ps2dev's SifDmaTransfer_t {src, dest, size, attr} are the
 * same four words: EE address, IOP address, size, attributes.
 */
typedef struct {
	void *src;	/* EE side */
	void *dest;	/* IOP side */
	int size;
	int attr;
} pad_sifdma;

#define PAD_RPC_ID1	0x80000100	/* new padman, both servers bound */
#define PAD_RPC_ID2	0x80000101
#define PAD_SIFCMD	0x80000019	/* padman frame signal */

/* padman RPC commands, in buffer.command */
#define PAD_CMD_OPEN		0x01
#define PAD_CMD_SET_MMODE	0x06
#define PAD_CMD_SET_ACTALIGN	0x08
#define PAD_CMD_SET_BTNINFO	0x0a
#define PAD_CMD_SET_VREF	0x0b
#define PAD_CMD_GET_PORTMAX	0x0c
#define PAD_CMD_GET_SLOTMAX	0x0d
#define PAD_CMD_CLOSE		0x0e
#define PAD_CMD_END		0x0f
#define PAD_CMD_INIT		0x10
#define PAD_CMD_GET_MODVER	0x12
#define PAD_CMD_SET_WARNING	0x14
#define PAD_CMD_SET_DMACB	0x18

/*
 * The ERX library-info tag.  Nothing references it, so a compiler newer than
 * the SDK's drops it unless told to keep it -- and it has to stay, because it
 * is what identifies the module.
 */
#if defined(__GNUC__) && __GNUC__ >= 4
__attribute__((used))
#endif
static char __ps2_libinfo__[16] = "PsIIlibpad  3020";

static int isInit = 0;
static int isWarning = 1;

/* the SIF CMD interrupt callback and the $gp to give it */
static int (*cbfunc)(int);
static void *Cb_Gp;

/* scePadSetFlushRate value, sent to the padman by the init command */
static int FlushRate = 0;

/* state and request-state string tables, indexed by the scePadState* /
 * scePadReqState* constants.  FindPad and the removed states 3/4 have no
 * string in the original (the entries point at the empty string).  The
 * 2.9 compiler emits their strings at the start of .rodata where the
 * original's compiler put them last; the string set matches. */
static const char *PadStateStr[] = {
	"DISCONNECT", "", "FINDCTP1", "", "", "EXECCMD", "STABLE", "ERROR",
};
static const char *ReqStateStr[] = {
	"COMPLETE", "FAILED", "BUSY",
};

static pad_sifclient padsif[2];

/*
 * One slot's EE-side bookkeeping, 28 bytes, addressed as
 * PadInfo + port*0x70 + slot*0x1c.  u14/u18 are only cleared at init.
 */
typedef struct {
	uint8_t *buf;		/* +0x00: user's pad buffer (padArea) */
	void *dma;		/* +0x04: this slot's dma_iop_data block */
	uint32_t padbuf;	/* +0x08: padman's IOP actuator DMA address */
	uint32_t dmaid;		/* +0x0c: sceSifSetDma id, 0 when idle */
	uint32_t open;		/* +0x10 */
	uint32_t u14;		/* +0x14 */
	uint32_t u18;		/* +0x18 */
} pad_slot;

static struct {
	pad_slot slot[4];
} padinfo[2];

#define PAD_SLOT(port, slot)	(&padinfo[(port)].slot[(slot)])

/*
 * Actuator request block, 32 bytes per slot, sent to the padman with a SIF
 * DMA.  +0 frame count, +4 = 1, +8 = 6, six data bytes at +12.
 */
typedef struct {
	uint32_t frame;
	uint32_t arg1;
	uint32_t arg2;
	uint8_t data[6];
} pad_dma;

static pad_dma dma_iop_data[2][4];

/*
 * The RPC buffer, sent and received whole (128 bytes).  Field use by
 * command:
 *
 *   +0 command
 *   +4 port (open/mode/actalign/btninfo/vref/close/slotmax/warning/dmacb)
 *   +8 slot
 *   +12 open result / mmode offs / align+btninfo+vref data / portmax,slotmax,
 *       end result
 *   +16 open addr / mmode lock / close 1 / init 0 / btninfo result
 *   +20 open padBuf (response) / mmode+align result / init FlushRate
 *   +28 vref result
 *
 * scePadSetWarningLevel reads its result from +8.
 */
static struct {
	uint32_t command;	/* +0 */
	uint32_t port;		/* +4 */
	uint32_t slot;		/* +8 */
	uint32_t result;	/* +12 */
	uint32_t u16;		/* +16 */
	uint32_t u20;		/* +20 */
	uint32_t u24;		/* +24 */
	uint32_t u28;		/* +28 */
	uint8_t tail[128 - 32];	/* the original's buffer is 128 bytes */
} buffer __attribute__((aligned(64)));

/* every command goes out through padsif[0] the same way */
static int
pad_rpc(void)
{
	return sceSifCallRpc(&padsif[0], 1, 0, &buffer, 128,
	    &buffer, 128, 0, 0);
}

/* bind unconditionally, then spin and rebind until the server pointer
 * is filled in (like the original's loop) */
static void
pad_bind(pad_sifclient *cd, unsigned int id)
{
	int r;

	for (;;) {
		r = sceSifBindRpc(cd, id, 0);
		if (r >= 0 && PAD_SERVER(cd) != 0)
			break;
		for (r = 0x10000; r != -1; r--)
			;
	}
}

static int scePadGetModVersion(void);	/* local in the original */

/*
 * SIF CMD interrupt handler: calls the registered callback with the frame
 * number from the padman's 32-byte packet, on the library's $gp.
 */
static void
_pad_intr_hdr(void *arg)
{
	int (*func)(int) = cbfunc;

	if (func != 0) {
		void *gp = SetGp(Cb_Gp);
		func(((int *)arg)[3]);
		SetGp(gp);
	}
	__asm__ __volatile__ ("sync");
	__asm__ __volatile__ ("ei");
}

/*
 * The init RPC and the command handler setup.  Local in the original.
 * mode is accepted and ignored, as in the original.
 */
static int
scePadInit2(int mode)
{
	uint32_t *p;
	int i, d;

	(void)mode;

	/*
	 * The original clears the slot heads and a few padsif words from one
	 * loop walking 0x1c strides; the padsif words are dead (bound again by
	 * the next scePadInit), so only the slot heads are reproduced.  The
	 * object clears all eight (four iterations, two ports each).
	 */
	for (i = 0; i < 8; i++) {
		p = (uint32_t *)&padinfo[i / 4].slot[i % 4];
		p[0x10 / 4] = 0;	/* open */
		p[0x14 / 4] = 0;	/* u14 */
		p[0x18 / 4] = 0;	/* u18 */
	}

	buffer.command = PAD_CMD_INIT;
	buffer.u16 = 0;
	buffer.u20 = (uint32_t)FlushRate;
	if (pad_rpc() < 0)
		return 0;

	d = DIntr();
	cbfunc = 0;
	PAD_ADDHANDLER(PAD_SIFCMD, _pad_intr_hdr);
	if (d)
		EIntr();

	return (int)buffer.result;
}

int
scePadInit(int mode)
{
	int ver, r;

	if (!isInit) {
		pad_bind(&padsif[0], PAD_RPC_ID1);
		pad_bind(&padsif[1], PAD_RPC_ID2);

		ver = scePadGetModVersion();
		if ((ver >> 8) != 4) {
			if (isWarning) {
				scePrintf("libpad: Module version mismatch ");
				scePrintf("[libpad.a = %d.%d, padman.irx = %d.%d]\n",
				    4, 0, ver >> 8, ver & 0xff);
			}
			return 0;
		}
	}

	/* the original returns the INIT RPC's result */
	r = scePadInit2(mode);
	isInit = 1;
	return r;
}

int
scePadEnd(void)
{
	int r;

	if (!isInit)
		return 1;

	scePadSetDmaCallback(0);

	buffer.command = PAD_CMD_END;
	if (pad_rpc() < 0)
		return 0;

	r = (int)buffer.result;
	sceSifRemoveCmdHandler(PAD_SIFCMD);

	/* beql: isInit is cleared only when the RPC result is 1;
	 * FlushRate is cleared unconditionally */
	if (r == 1)
		isInit = 0;
	FlushRate = 0;

	return r;
}

/*
 * Send this slot's actuator request block to the padman.  Local in the
 * original.
 */
static int
_send_to_iop(int port, int slot)
{
	pad_slot *ps = PAD_SLOT(port, slot);
	pad_dma *dma = ps->dma;
	pad_sifdma xfer;
	uint32_t frame;
	int r;

	if (ps->dmaid != 0 && sceSifDmaStat(ps->dmaid) >= 0) {
		if (isWarning)
			scePrintf("libpad: sceSifSetDma faild\n");
		return 0;
	}

	frame = dma->frame + 1;
	/* the frame store precedes the flush: the count lives in the
	 * freshly written-back line */
	dma->frame = frame;
	SyncDCache(dma, (uint8_t *)dma + 31);
	xfer.src = dma;
	xfer.dest = (void *)(ps->padbuf + (frame & 1) * 32);
	xfer.size = 32;
	xfer.attr = 0;
	r = PAD_SETDMA(&xfer);
	if (r == 0) {
		if (isWarning)
			scePrintf("libpad: sceSifSetDma faild\n");
		return 0;
	}
	ps->dmaid = r;

	return 1;
}

int
scePadPortOpen(int port, int slot, void *addr)
{
	pad_slot *ps = PAD_SLOT(port, slot);
	uint8_t *buf = addr;
	int i;

	if ((uint32_t)addr & 0x3f) {
		if (isWarning)
			scePrintf("libpad: buffer addr is not 64 byte align. %08x\n",
			    (uint32_t)addr);
		return 0;
	}

	if (ps->open == 1) {
		if (isWarning)
			scePrintf("libpad: pad port is already open [%d][%d]\n",
			    port, slot);
		return 0;
	}

	/* initialise both 128-byte halves of the user's buffer */
	for (i = 0; i < 2; i++) {
		*(uint32_t *)(buf + 0x58) = 0;	/* frame */
		buf[0x70] = scePadStateExecCmd;
		buf[0x71] = scePadReqStateBusy;
		buf[0x67] = 0;
		memset(buf, 0xff, 32);		/* button data */
		*(uint32_t *)(buf + 0x60) = 0;	/* length */
		buf += 128;
	}

	buffer.command = PAD_CMD_OPEN;
	buffer.port = (uint32_t)port;
	buffer.slot = (uint32_t)slot;
	buffer.u16 = (uint32_t)addr;
	if (pad_rpc() < 0)
		return 0;

	ps->open = 1;
	ps->padbuf = buffer.u20;	/* the padman's actuator buffer */
	ps->dmaid = 0;
	ps->buf = addr;
	ps->dma = &dma_iop_data[port][slot];
	dma_iop_data[port][slot].frame = 0;

	return (int)buffer.result;
}

int
scePadPortClose(int port, int slot)
{
	pad_slot *ps = PAD_SLOT(port, slot);
	int r;

	if (ps->open == 0)
		return 0;

	buffer.command = PAD_CMD_CLOSE;
	buffer.port = (uint32_t)port;
	buffer.slot = (uint32_t)slot;
	buffer.u16 = 1;
	r = pad_rpc();

	if (r < 0)
		return 0;

	/* bgezl: the open flag is cleared only when the RPC succeeded */
	ps->open = 0;

	return (int)buffer.result;
}

/*
 * Return a pointer to the newer 128-byte half of the user's buffer for this
 * slot, copying it to dst when given.  Local in the original.
 */
static uint8_t *
scePadGetDmaStr(int port, int slot, void *dst)
{
	pad_slot *ps = PAD_SLOT(port, slot);
	uint8_t *buf = ps->buf;
	int f0, f1;
	int d;

	d = DIntr();
	SyncDCache(buf, buf + 255);
	f0 = *(uint32_t *)(buf + 0x58);
	f1 = *(uint32_t *)(buf + 0xd8);
	if (f0 < f1)
		buf += 128;
	if (dst != 0)
		memcpy(dst, buf, 128);
	if (d)
		EIntr();

	return buf;
}

int
scePadGetFrameCount(int port, int slot)
{
	uint8_t *p;

	if (PAD_SLOT(port, slot)->open == 0)
		return 0;

	p = scePadGetDmaStr(port, slot, 0);
	return (int)*(uint32_t *)(p + 0x58);
}

int
scePadRead(int port, int slot, unsigned char *rdata)
{
	uint8_t st[128];

	if (PAD_SLOT(port, slot)->open == 0)
		return 0;

	scePadGetDmaStr(port, slot, st);
	memcpy(rdata, st, *(uint32_t *)(st + 0x60));
	return (int)*(uint32_t *)(st + 0x60);
}

int
scePadGetState(int port, int slot)
{
	uint8_t st[128];
	uint8_t *p;

	if (PAD_SLOT(port, slot)->open == 0)
		return scePadStateClosed;

	scePadGetDmaStr(port, slot, st);
	if (st[0x70] != scePadStateStable)
		return st[0x70];
	if (st[0x71] == scePadReqStateBusy)
		return scePadStateExecCmd;
	return st[0x70];
}

void
scePadStateIntToStr(int state, char *str)
{
	if ((unsigned int)state < 8)
		strcpy(str, PadStateStr[state]);
	else
		str[0] = '\0';
}

/* local in the original */
static int
scePadSetReqState(int port, int slot, int state)
{
	uint8_t *p;
	int d;

	if (PAD_SLOT(port, slot)->open == 0)
		return 0;

	d = DIntr();
	p = scePadGetDmaStr(port, slot, 0);
	p[0x71] = (uint8_t)state;
	SyncDCache(p, p + 127);
	if (d)
		EIntr();

	return 1;
}

int
scePadGetReqState(int port, int slot)
{
	uint8_t *p;

	if (PAD_SLOT(port, slot)->open == 0)
		return 0;

	p = scePadGetDmaStr(port, slot, 0);
	return p[0x71];
}

void
scePadReqIntToStr(int state, char *str)
{
	if ((unsigned int)state < 4)
		strcpy(str, ReqStateStr[state]);
	else
		str[0] = '\0';
}

int
scePadInfoAct(int port, int slot, int actno, int term)
{
	uint8_t st[128];

	if (PAD_SLOT(port, slot)->open == 0)
		return 0;

	scePadGetDmaStr(port, slot, st);
	if (st[0x72] != 1)	/* currentTask */
		return 0;
	if (st[0x64] < 2)	/* modeConfig */
		return 0;
	if (actno < (int)st[0x6a]) {	/* nrOfActuators */
		if (actno == -1)
			return st[0x6a];
		switch (term) {
		case InfoActFunc:
			return st[0x30 + actno * 4 + 0];
		case InfoActSub:
			return st[0x30 + actno * 4 + 1];
		case InfoActSize:
			return st[0x30 + actno * 4 + 2];
		case InfoActCurr:
			return st[0x30 + actno * 4 + 3];
			/* InfoActSign (5) falls through to 0 */
		}
	}
	return 0;
}

int
scePadInfoComb(int port, int slot, int listno, int offs)
{
	uint8_t st[128];

	if (PAD_SLOT(port, slot)->open == 0)
		return 0;

	scePadGetDmaStr(port, slot, st);
	if (st[0x72] != 1)
		return 0;
	if (st[0x64] < 2)
		return 0;
	if (listno == -1)
		return st[0x6b];	/* numActComb */
	if (listno >= (int)st[0x6b])
		return 0;
	switch (offs) {
	case -1:
		return st[listno * 4 + 0x40];
	case 0:
		return st[listno * 4 + 0x41];
	case 1:
		return st[listno * 4 + 0x42];
	case 2:
		return st[listno * 4 + 0x43];
	}
	return 0;
}

int
scePadInfoMode(int port, int slot, int term, int offs)
{
	uint8_t st[128];
	uint8_t *p;

	if (PAD_SLOT(port, slot)->open == 0)
		return 0;

	p = scePadGetDmaStr(port, slot, st);
	if (p[0x72] != 1)
		return 0;
	if (p[0x71] == scePadReqStateBusy)
		return 0;
	switch (term) {
	case InfoModeCurID:
		if (st[0x65] == 0xf3)
			return 0;
		return st[0x65] >> 4;
	case InfoModeCurExID:
		if (st[0x64] == 1)
			return 0;
		/* sll v0,v0,1: st[0x69] scales into a halfword index in the
		 * mode-id table at 0x50 */
		return *(uint16_t *)(st + 0x50 + st[0x69] * 2);
	case InfoModeCurExOffs:
		if (st[0x64] == 1)
			return 0;
		return st[0x69];
	case InfoModeIdTable:
		if (st[0x64] == 1)
			return 0;
		if (offs == -1)
			return st[0x68];	/* nrOfModes */
		if (offs >= (int)st[0x68])
			return 0;
		return *(uint16_t *)(st + 0x50 + offs * 2);
	}
	return 0;
}

int
scePadSetMainMode(int port, int slot, int offs, int lock)
{
	buffer.command = PAD_CMD_SET_MMODE;
	buffer.port = (uint32_t)port;
	buffer.slot = (uint32_t)slot;
	buffer.result = (uint32_t)offs;
	buffer.u16 = (uint32_t)lock;
	if (pad_rpc() < 0)
		return 0;
	if (buffer.u20 == 1)
		scePadSetReqState(port, slot, scePadReqStateBusy);
	return (int)buffer.u20;
}

int
scePadSetActDirect(int port, int slot, const unsigned char *data)
{
	uint8_t st[128];
	pad_dma *dma;

	scePadGetDmaStr(port, slot, st);
	if (st[0x72] != 1)
		return 0;

	dma = PAD_SLOT(port, slot)->dma;
	memcpy(dma->data, data, 6);
	dma->arg1 = 1;
	dma->arg2 = 6;
	return _send_to_iop(port, slot) ? 1 : 0;
}

int
scePadSetActAlign(int port, int slot, const unsigned char *data)
{
	buffer.command = PAD_CMD_SET_ACTALIGN;
	buffer.port = (uint32_t)port;
	buffer.slot = (uint32_t)slot;
	memcpy(&buffer.result, data, 6);
	if (pad_rpc() < 0)
		return 0;
	if (buffer.u20 == 1)
		scePadSetReqState(port, slot, scePadReqStateBusy);
	return (int)buffer.u20;
}

/* local in the original */
static int
scePadGetButtonMask(int port, int slot)
{
	uint8_t st[128];

	if (PAD_SLOT(port, slot)->open == 0)
		return 0;

	scePadGetDmaStr(port, slot, st);
	if (st[0x72] != 1)
		return 0;
	if (st[0x64] < 2)
		return 0;
	if (st[0x66] < 2)
		return 0;
	return (int32_t)((st[0x7c] << 24) | (st[0x7b] << 16) |
	    (st[0x7a] << 8) | st[0x79]);
}

/* local in the original */
static int
scePadSetButtonInfo(int port, int slot, int btninfo)
{
	buffer.command = PAD_CMD_SET_BTNINFO;
	buffer.port = (uint32_t)port;
	buffer.slot = (uint32_t)slot;
	buffer.result = (uint32_t)btninfo;
	if (pad_rpc() < 0)
		return 0;
	if (buffer.u16 == 1)
		scePadSetReqState(port, slot, scePadReqStateBusy);
	return (int)buffer.u16;
}

int
scePadInfoPressMode(int port, int slot)
{
	uint8_t st[128];

	if (PAD_SLOT(port, slot)->open == 0)
		return 0;

	scePadGetDmaStr(port, slot, st);
	if (st[0x72] != 1)
		return 0;
	if (st[0x64] < 2)
		return 0;
	return (st[0x66] & 2) ? 1 : 0;
}

int
scePadEnterPressMode(int port, int slot)
{
	if (PAD_SLOT(port, slot)->open == 0)
		return 0;
	return scePadSetButtonInfo(port, slot, 0xfff);
}

int
scePadExitPressMode(int port, int slot)
{
	if (PAD_SLOT(port, slot)->open == 0)
		return 0;
	return scePadSetButtonInfo(port, slot, 0);
}

/* local in the original */
static int
scePadSetVrefParam(int port, int slot, const unsigned char *data)
{
	buffer.command = PAD_CMD_SET_VREF;
	buffer.port = (uint32_t)port;
	buffer.slot = (uint32_t)slot;
	memcpy(&buffer.result, data, 12);
	if (pad_rpc() < 0)
		return 0;
	if (buffer.u28 == 1)
		scePadSetReqState(port, slot, scePadReqStateBusy);
	return (int)buffer.u28;
}

/* local in the original */
static int
scePadGetPortMax(void)
{
	buffer.command = PAD_CMD_GET_PORTMAX;
	if (pad_rpc() < 0)
		return 0;
	return (int)buffer.result;
}

int
scePadGetSlotMax(int port)
{
	buffer.command = PAD_CMD_GET_SLOTMAX;
	buffer.port = (uint32_t)port;
	if (pad_rpc() < 0)
		return 0;
	return (int)buffer.result;
}

/* local in the original */
static int
scePadGetModVersion(void)
{
	buffer.command = PAD_CMD_GET_MODVER;
	if (pad_rpc() < 0)
		return 0;
	return (int)buffer.result;
}

int
scePadSetWarningLevel(int level)
{
	buffer.command = PAD_CMD_SET_WARNING;
	buffer.port = (uint32_t)level;
	if (pad_rpc() < 0)
		return 0;
	return (int)buffer.slot;	/* result lives at +8 for this command */
}

int *
scePadSetDmaCallback(int (*func)(int))
{
	int (*old)(int) = cbfunc;
	int d;

	if (func == 0) {
		buffer.command = PAD_CMD_SET_DMACB;
		buffer.port = 0;
		cbfunc = 0;
		while (pad_rpc() < 0)
			;
		return (int *)old;
	}

	if (old != 0) {
		d = DIntr();
		Cb_Gp = GetGp();
		cbfunc = func;
		if (d)
			EIntr();
		return (int *)old;
	}

	buffer.command = PAD_CMD_SET_DMACB;
	buffer.port = 1;
	while (pad_rpc() < 0)
		;

	d = DIntr();
	Cb_Gp = GetGp();
	cbfunc = func;
	if (d)
		EIntr();

	return (int *)old;
}

int
scePadSetFlushRate(int rate)
{
	/*
	 * The original checks the range first and gates it on rate != 0: a zero
	 * rate clears FlushRate and succeeds unconditionally.
	 */
	if (0xc348u < (unsigned int)(rate - 16675) && rate != 0)
		return 0;
	FlushRate = rate;
	return 1;
}
