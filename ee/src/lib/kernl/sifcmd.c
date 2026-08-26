/* sifcmd.c -- the SIF command layer: short packets with a handler table.
 *
 * 1.0's internal per-slot shape is 8 bytes (func, data) -- NOT the public
 * 12-byte sceSifCmdData (func, data, gp) <sifcmd.h> declares. Confirmed by
 * sceSifAddCmdHandler/RemoveCmdHandler's indexing math (`fcode << 3`, i.e.
 * exactly *8) and by the dispatcher in the DMAC5 interrupt handler, which
 * loads only two words per slot. The `gp` field is presumably a later
 * addition (see LIBKERNL-PLAN.md's diff-forward milestones); this file's
 * public entry points still take `sceSifCmdData *` to match the existing
 * header, they just only look at the first two words.
 *
 * The runtime state (_data_table in the reference) is one 8-word struct:
 *   [0] uncached _pckt_buffer pointer     [1] uncached _send_buffer pointer
 *   [2] iopbuf: IOP-side receive address  [3] sys handler table pointer
 *   [4] sys handler table slot count      [5] user handler table pointer
 *   [6] user handler table slot count     [7] soft_reg pointer
 * (word indices; see the struct below, UNCHANGED at 2.0 -- confirmed field
 * for field against the 2.0 object, every access site reads the same byte
 * offset it did in 1.0). Cross-checked field for field against ps2sdk's
 * independently-written ee/kernel/src/sifcmd.c, which says outright that
 * its analogous `struct cmd_data` is "binary compatible with the SCE
 * libs" -- same 8 words in the same order, just ps2sdk's `unused`/`iopbuf`
 * naming makes word[2]'s purpose obvious, where the 1.0 disassembly alone
 * did not (see _change_addr below). sceSifInitCmd default-points the sys
 * table at _sys_buffer, a zeroed 32-slot (256B) array; sceSifSetSysCmdBuffer/
 * SetCmdBuffer just overwrite the pointer+count pair, same as the reference.
 *
 * Reconstructed from SCE's 1.0 sifcmd.o (DTL-S12000), then rebuilt at 2.0's
 * shape (DTL-S12010) -- 0/9 byte-identical to 1.0, see LIBKERNL-PLAN.md's
 * "Milestone 1.5 sifcmd.o RESULTS" for the real 2.0 changes:
 *
 * (1) `_sceSifInitCheck` (1.0, dead: never read or written by the object)
 *     becomes `_cmd_init_check`, a REAL init/exit guard -- sceSifInitCmd now
 *     skips its whole body on a second call unless sceSifExitCmd ran first.
 *     1.0 had no such guard: calling sceSifInitCmd twice would register a
 *     second DMAC5 handler and re-run the whole handshake.
 * (2) A new pre-flight step after EnableDmac(5): clear a stale D_STAT SIF0
 *     (channel 5) completion flag if set, then call sceSifSetDChain() if
 *     the SIF0 DMA channel's tag-transfer ("start") bit isn't already set.
 *     Confirmed byte for byte against ps2sdk's independent reimplementation
 *     of this exact same pair of checks (its DMAC_COMM_STAT/STAT_SIF0 and
 *     DMAC_SIF0_CHCR/CHCR_STR match D_STAT/D_STAT_CIS5_M and D5_CHCR/
 *     D_CHCR_STR_M here bit for bit).
 * (3) The fast-reinit CHANGE_SADDR packet moves from a stack local to
 *     static storage (`_csdata`): the call that sends it is now a genuine
 *     tail call (frame popped before the jump), so a stack local would not
 *     survive to be read.
 * (4) `sif0_handleid` shrinks from a 2-slot array (index 1 was always dead
 *     in 1.0 too) to a single int; sceSifExitCmd now resets
 *     `_cmd_init_check` to 0 after tearing down, closing the loop with (1).
 * (5) The disable-interrupts bracket at the top of sceSifInitCmd upgrades
 *     from 1.0's bare unconditional `di` to the verified retry loop (di
 *     does not take effect until the pipeline drains) already established
 *     for cache.c/tty.c/glue.c; inlined raw asm at 2.0 (matching that same
 *     idiom), but 2.4 swaps it for a DIntr()/EIntr() call pair -- see the
 *     2.4 diff-forward note below.
 * (6) _sceSifCmdIntrHdlr now `ei`s immediately after entry (nested-interrupt
 *     friendly), before copying/dispatching the packet; 1.0 processes the
 *     whole handler with interrupts still masked from the outer ISR chain.
 *
 * 2.4 diff-forward (landed): sceSifInitCmd's inlined `di\n\tsync.p` retry
 * loop and the unconditional `ei` in its "already initialized" branch both
 * become DIntr()/EIntr() calls -- confirmed via extracted-object diff
 * against the real 2.4 sifcmd.o. The "already initialized" branch's
 * epilogue also duplicates inline (its own register-restore + a genuine
 * tail call to EIntr) rather than jumping forward to a shared epilogue at
 * the end of the function the way 2.0 did -- the else-branch no longer
 * needs one, since neither branch has anything left to do after its own
 * EIntr() call. _sceSifCmdIntrHdlr's entry `ei` (item 6 above) also
 * becomes an EIntr() call; the trailing `sync;ei` pair near the end of the
 * same function stays inlined raw asm, unconverted -- an inconsistency
 * SCE's own object shows, reproduced as observed rather than unified.
 * Everything else in this file (_set_sreg/_change_addr/GetSreg/SetSreg/
 * GetDataTable/SetCmdBuffer/SetSysCmdBuffer/AddCmdHandler/
 * RemoveCmdHandler/_sceSifSendCmd/sceSifSendCmd/isceSifSendCmd/
 * sceSifWriteBackDCache) is byte-identical to 2.0 -- confirmed via
 * extracted-object diff, zero work needed.
 */
#include "libkernl.h"
#include "eekernel.h"
#include <eeregs.h>
#include <sif.h>
#include <sifcmd.h>

#define UNCACHED(p)	((void *)((int)(p) | 0x20000000))

typedef struct {
	sceSifCmdHandler	func;
	void			*data;
} _CmdSlot;

typedef struct {
	void		*pbuf;		/* uncached _pckt_buffer */
	void		*sbuf;		/* uncached _send_buffer, otherwise unused */
	void		*iopbuf;	/* IOP's receive buffer address */
	_CmdSlot	*systab;
	int		syscount;
	_CmdSlot	*usertab;
	int		usercount;
	unsigned int	*softreg;
} _CmdData;

static int _cmd_init_check = 0;
static char _pckt_buffer[128];
static char _send_buffer[64];
static sceSifCmdCSData _csdata;
static int sif0_handleid;
static _CmdData _data_table;
static _CmdSlot _sys_buffer[32] __attribute__((aligned(64)));
static unsigned int soft_reg[32];

/* ------------------------------------------------------------------ *
 * the two built-in system handlers
 * ------------------------------------------------------------------ */

static void
_set_sreg(void *packet, void *opt)
{
	sceSifCmdSRData *p = packet;
	_CmdData *dt = opt;

	dt->softreg[p->rno] = p->value;
}

/* SIF_CMDC_CHANGE_SADDR's handler: the IOP is telling us (or we're
 * telling ourselves, via sceSifInitCmd's fast-reinit path) the address
 * it will use from now on.  Writes to _data_table.iopbuf (offset 8),
 * confirmed against ps2sdk's change_addr(): "cmd_data->iopbuf = pkt->buf;" */
static void
_change_addr(void *packet, void *opt)
{
	sceSifCmdCSData *p = packet;
	_CmdData *dt = opt;

	dt->iopbuf = p->newaddr;
}

/* ------------------------------------------------------------------ *
 * software registers
 * ------------------------------------------------------------------ */

unsigned int
sceSifGetSreg(int rno)
{
	return soft_reg[rno];
}

unsigned int
sceSifSetSreg(int rno, unsigned int value)
{
	soft_reg[rno] = value;
	return value;
}

/* ------------------------------------------------------------------ *
 * handler tables
 * ------------------------------------------------------------------ */

void *
sceSifGetDataTable(void)
{
	return &_data_table;
}

/* ------------------------------------------------------------------ *
 * init/exit
 * ------------------------------------------------------------------ */

static int _sceSifCmdIntrHdlr(int channel);

/* The handshake mirrors ps2sdk's sceSifInitCmd() step for step (poll
 * SIF_SMFLG for SIF_STAT_CMDINIT, ack it, exchange buffer addresses),
 * down to which register carries which value -- see the comment on
 * SIF_MAINADDR et al in <sif.h>.  One difference from ps2sdk, taken
 * as-is from the reference: the fast-reinit path (IOP already has our
 * SUBADDR) hands the IOP the *cached* address of _pckt_buffer, not the
 * uncached one stored in _data_table.pbuf. */
void
sceSifInitCmd(void)
{
	int i;

	DIntr();

	if (_cmd_init_check) {
		EIntr();
	} else {
		_cmd_init_check = 1;

		_data_table.pbuf = UNCACHED(_pckt_buffer);
		_data_table.sbuf = UNCACHED(_send_buffer);
		_data_table.iopbuf = 0;
		_data_table.systab = _sys_buffer;
		_data_table.syscount = 32;
		_data_table.usertab = 0;
		_data_table.usercount = 0;
		_data_table.softreg = soft_reg;

		for (i = 0; i < 32; i++) {
			_sys_buffer[i].func = 0;
			_sys_buffer[i].data = 0;
		}
		for (i = 0; i < 32; i++)
			soft_reg[i] = 0;

		_sys_buffer[0].func = _change_addr;
		_sys_buffer[1].func = _set_sreg;
		_sys_buffer[1].data = &_data_table;
		_sys_buffer[0].data = &_data_table;

		EIntr();
		FlushCache(0);

		sif0_handleid = AddDmacHandler(5, _sceSifCmdIntrHdlr, 0);
		EnableDmac(5);

		if (*D_STAT & D_STAT_CIS5_M)
			*D_STAT = D_STAT_CIS5_M;
		if (!(*D5_CHCR & D_CHCR_STR_M))
			sceSifSetDChain();

		/* 2.4.2 shape, confirmed against the reference object -- and
		 * the fix for a real post-reboot hang: when the SYSREG
		 * mirror is empty (cold boot, or just after sceSifRebootIop
		 * cleared it), WAIT for the IOP's SIFCMD-up flag and read
		 * its receive address from the hardware SUBADDR register;
		 * the reference never writes SIF_MAINADDR/SIF_MSFLG here at
		 * all.  Then, in BOTH cases, tell the IOP our own receive
		 * buffer with a CHANGE_SADDR command: a freshly rebooted
		 * IOP's sifman has already cached whatever EE address the
		 * previous kernel registered, and the command is the only
		 * thing that updates it (without it, the IOP's replies DMA
		 * into the stale buffer and sceSifInitRpc's announce
		 * handshake never completes). */
		if ((_data_table.iopbuf = (void *)sceSifGetReg(SIF_SYSREG_SUBADDR)) != 0) {
			_csdata.newaddr = _pckt_buffer;
			sceSifSendCmd(SIF_CMDC_CHANGE_SADDR, &_csdata,
			    sizeof _csdata, 0, 0, 0);
		} else {
			while (!(sceSifGetReg(SIF_SMFLG) & SIF_STAT_CMDINIT))
				;
			_data_table.iopbuf = (void *)sceSifGetReg(SIF_SUBADDR);
			sceSifSetReg(SIF_SYSREG_SUBADDR, (unsigned int)_data_table.iopbuf);
			sceSifSetReg(SIF_SYSREG_MAINADDR, (unsigned int)&_data_table);
			/* NOT CHANGE_SADDR: a freshly booted IOP ignores that
			 * until it has seen an INIT_CMD.  The reference sends
			 * INIT_CMD (opt 0) carrying the same newaddr payload
			 * -- that is the packet that registers the EE's
			 * receive buffer with the new IOP kernel. */
			_csdata.newaddr = _pckt_buffer;
			sceSifSendCmd(SIF_CMDC_INIT_CMD, &_csdata,
			    sizeof _csdata, 0, 0, 0);
		}
	}
}

void
sceSifExitCmd(void)
{
	DisableDmac(5);
	RemoveDmacHandler(5, sif0_handleid);
	_cmd_init_check = 0;
}

sceSifCmdData *
sceSifSetCmdBuffer(sceSifCmdData *table, int count)
{
	sceSifCmdData *old = (sceSifCmdData *)_data_table.usertab;

	_data_table.usertab = (_CmdSlot *)table;
	_data_table.usercount = count;
	return old;
}

sceSifCmdData *
sceSifSetSysCmdBuffer(sceSifCmdData *table, int count)
{
	sceSifCmdData *old = (sceSifCmdData *)_data_table.systab;

	_data_table.systab = (_CmdSlot *)table;
	_data_table.syscount = count;
	return old;
}

void
sceSifAddCmdHandler(unsigned int fcode, sceSifCmdHandler handler, void *data)
{
	int off = fcode << 3;
	_CmdSlot *tab;
	_CmdSlot *slot;

	if((int)fcode < 0)
		tab = _data_table.systab;
	else
		tab = _data_table.usertab;

	slot = (_CmdSlot *)((char *)tab + off);
	slot->func = handler;
	slot->data = data;
}

void
sceSifRemoveCmdHandler(unsigned int fcode)
{
	int off = fcode << 3;
	_CmdSlot *tab;

	if((int)fcode < 0)
		tab = _data_table.systab;
	else
		tab = _data_table.usertab;

	((_CmdSlot *)((char *)tab + off))->func = 0;
}

/* ------------------------------------------------------------------ *
 * sending commands
 * ------------------------------------------------------------------ */

/* Not hand-written: with every call site visible in this translation
 * unit, ee-gcc 2.9 chooses to pass this static function's 5th-7th
 * arguments in $t0-$t2 instead of spilling them to the stack.
 * sceSifSendCmd/isceSifSendCmd below are the register-shuffling stubs
 * that produces at their call sites -- also compiler output, not
 * transcribed by hand. */
static unsigned int
_sceSifSendCmd(unsigned int fcode, int mode, void *packet, int packet_size,
    void *src, void *dest, int size)
{
	sceSifCmdHdr *header = packet;
	sceSifDmaData dmat[2];
	int count;

	if ((unsigned int)(packet_size - 16) >= 97)
		return 0;

	count = 0;
	if (size > 0) {
		header->daddr = (unsigned int)dest;
		header->dsize = size;
		dmat[count].data = (unsigned int)src;
		dmat[count].addr = (unsigned int)dest;
		dmat[count].size = size;
		dmat[count].mode = 0;
		count++;
		if (mode & SIF_CMDM_WBDC)
			sceSifWriteBackDCache(src, size);
	} else {
		header->daddr = 0;
		header->dsize = 0;
	}

	dmat[count].data = (unsigned int)packet;
	dmat[count].addr = (unsigned int)_data_table.iopbuf;
	dmat[count].size = packet_size;
	dmat[count].mode = SIF_DMA_ERT | SIF_DMA_INT_O;
	header->fcode = fcode;
	header->psize = packet_size;
	sceSifWriteBackDCache(packet, packet_size);
	count++;

	if (mode & SIF_CMDM_INTR)
		return isceSifSetDma(dmat, count);
	else
		return sceSifSetDma(dmat, count);
}

unsigned int
sceSifSendCmd(unsigned int fcode, void *packet, int packet_size, void *src,
    void *dest, int size)
{
	return _sceSifSendCmd(fcode, 0, packet, packet_size, src, dest, size);
}

unsigned int
isceSifSendCmd(unsigned int fcode, void *packet, int packet_size, void *src,
    void *dest, int size)
{
	return _sceSifSendCmd(fcode, SIF_CMDM_INTR, packet, packet_size, src,
	    dest, size);
}

/* ------------------------------------------------------------------ *
 * receiving commands
 * ------------------------------------------------------------------ */

/* Registered on DMAC channel 5 by sceSifInitCmd.  Copies the packet out
 * of the uncached receive buffer with quadword loads/stores (matching
 * the reference's lq/sq loop; see u_long128 in <eetypes.h>), re-arms
 * the DMA chain, then dispatches by fcode: the system table if the sign
 * bit is set (SIF_CMDI_SYSTEM), the user table otherwise -- the same
 * sign test sceSifAddCmdHandler uses. */
static int
_sceSifCmdIntrHdlr(int channel)
{
	_CmdData *dt = &_data_table;
	sceSifCmdHdr *header;
	u_long128 packet[8];
	int size, pktquads;

	EIntr();

	header = dt->pbuf;
	size = header->psize;
	if (size == 0)
		return 0;

	pktquads = (size + 15) >> 4;
	header->psize = 0;
	if (pktquads > 0) {
		u_long128 *src = (u_long128 *)dt->pbuf;
		u_long128 *dst = packet;
		int n = pktquads;

		do {
			*dst++ = *src++;
		} while (--n);
	}

	isceSifSetDChain();

	header = (sceSifCmdHdr *)packet;
	if ((int)header->fcode < 0) {
		int id = header->fcode & ~SIF_CMDI_SYSTEM;

		if (id < dt->syscount) {
			_CmdSlot *slot = &dt->systab[id];
			if (slot->func)
				slot->func(packet, slot->data);
		}
	} else {
		int id = header->fcode;

		if (id < dt->usercount) {
			_CmdSlot *slot = &dt->usertab[id];
			if (slot->func)
				slot->func(packet, slot->data);
		}
	}
	/* the reference re-enables interrupts on the way out (the same
	 * raw sync/ei its entry-`ei` nested-interrupt policy implies) --
	 * restored here after the reconstruction had dropped it */
	__asm__ volatile("sync\n\tei" ::: "memory");
	return 0;
}

/* ------------------------------------------------------------------ *
 * teardown
 * ------------------------------------------------------------------ */

/* Hand-written, not compiled: the reference is a manually 8x-unrolled
 * writeback loop (64B/cache-line strides, a remainder pass for counts
 * not a multiple of 8) that reads like assembly a compiler wouldn't
 * produce from a plain C loop.  Transcribed instruction for instruction
 * rather than guessed at from C. */
void
sceSifWriteBackDCache(const void *ptr, int size)
{
	__asm__ volatile(
		".set noreorder\n\t"
		"lui $25, 0xffff\n\t"
		"ori $25, $25, 0xffc0\n\t"
		"blez %1, 2f\n\t"
		"addu $10, %0, %1\n\t"
		"and $8, %0, $25\n\t"
		"addiu $10, $10, -1\n\t"
		"and $9, $10, $25\n\t"
		"subu $10, $9, $8\n\t"
		"srl $11, $10, 6\n\t"
		"addiu $11, $11, 1\n\t"
		"andi $9, $11, 7\n\t"
		"beqz $9, 1f\n\t"
		"srl $10, $11, 3\n\t"
	"3:\n\t"
		"sync\n\t"
		"cache 0x18, 0($8)\n\t"
		"sync\n\t"
		"addiu $9, $9, -1\n\t"
		"bgtz $9, 3b\n\t"
		"addiu $8, $8, 64\n\t"
	"1:\n\t"
		"beqz $10, 2f\n\t"
	"4:\n\t"
		"addiu $10, $10, -1\n\t"
		"sync\n\t"
		"cache 0x18, 0($8)\n\t"
		"sync\n\t"
		"cache 0x18, 64($8)\n\t"
		"sync\n\t"
		"cache 0x18, 128($8)\n\t"
		"sync\n\t"
		"cache 0x18, 192($8)\n\t"
		"sync\n\t"
		"cache 0x18, 256($8)\n\t"
		"sync\n\t"
		"cache 0x18, 320($8)\n\t"
		"sync\n\t"
		"cache 0x18, 384($8)\n\t"
		"sync\n\t"
		"cache 0x18, 448($8)\n\t"
		"sync\n\t"
		"bgtz $10, 4b\n\t"
		"addiu $8, $8, 512\n\t"
	"2:\n\t"
		".set reorder"
		:
		: "r"(ptr), "r"(size)
		: "$8", "$9", "$10", "$11", "$25", "memory");
}
