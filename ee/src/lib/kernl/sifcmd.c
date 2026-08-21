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
 *   [0] uncached _packet_buffer pointer   [1] uncached _send_buffer pointer
 *   [2] iopbuf: IOP-side receive address  [3] sys handler table pointer
 *   [4] sys handler table slot count      [5] user handler table pointer
 *   [6] user handler table slot count     [7] soft_reg pointer
 * (word indices; see the struct below). Cross-checked field for field
 * against ps2sdk's independently-written ee/kernel/src/sifcmd.c, which
 * says outright that its analogous `struct cmd_data` is "binary
 * compatible with the SCE libs" -- same 8 words in the same order, just
 * ps2sdk's `unused`/`iopbuf` naming makes word[2]'s purpose obvious,
 * where the 1.0 disassembly alone did not (see _change_addr below).
 * sceSifInitCmd default-points the sys table at _sys_buffer, a zeroed
 * 32-slot (256B) array; sceSifSetSysCmdBuffer/SetCmdBuffer just
 * overwrite the pointer+count pair, same as the reference.
 *
 * Reconstructed from SCE's 1.0 sifcmd.o (DTL-S12000).
 */
#include "libkernl.h"
#include "eekernel.h"
#include <sif.h>
#include <sifcmd.h>

#define UNCACHED(p)	((void *)((int)(p) | 0x20000000))

typedef struct {
	sceSifCmdHandler	func;
	void			*data;
} _CmdSlot;

typedef struct {
	void		*pbuf;		/* uncached _packet_buffer */
	void		*sbuf;		/* uncached _send_buffer, otherwise unused */
	void		*iopbuf;	/* IOP's receive buffer address */
	_CmdSlot	*systab;
	int		syscount;
	_CmdSlot	*usertab;
	int		usercount;
	unsigned int	*softreg;
} _CmdData;

static int _sceSifInitCheck = 0;
static char _packet_buffer[128];
static char _send_buffer[64];
static int sif0_handleid[2];
static _CmdData _data_table;
static _CmdSlot _sys_buffer[32];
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
 * SIF_MAINADDR et al in <sif.h>.  Two differences from ps2sdk, both
 * taken as-is from the reference: no "already initialized" guard (see
 * the note on _sceSifInitCheck at the top of this file -- it exists in
 * .data but nothing in this object ever reads or writes it), and the
 * fast-reinit path (IOP already has our SUBADDR) hands the IOP the
 * *cached* address of _packet_buffer, not the uncached one stored in
 * _data_table.pbuf. */
void
sceSifInitCmd(void)
{
	int i;

	__asm__ __volatile__("di");

	_data_table.pbuf = UNCACHED(_packet_buffer);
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

	__asm__ __volatile__("ei");
	FlushCache(0);

	sif0_handleid[0] = AddDmacHandler(5, _sceSifCmdIntrHdlr, 0);
	EnableDmac(5);

	if ((_data_table.iopbuf = (void *)sceSifGetReg(SIF_SYSREG_SUBADDR)) != 0) {
		sceSifCmdCSData packet;

		packet.newaddr = _packet_buffer;
		sceSifSendCmd(SIF_CMDC_CHANGE_SADDR, &packet, sizeof packet, 0, 0, 0);
	} else {
		sceSifSetReg(SIF_MAINADDR, (unsigned int)_packet_buffer);
		sceSifSetReg(SIF_MSFLG, SIF_STAT_CMDINIT);
		while (!(sceSifGetReg(SIF_SMFLG) & SIF_STAT_CMDINIT))
			;
		sceSifSetReg(SIF_SMFLG, SIF_STAT_CMDINIT);

		_data_table.iopbuf = (void *)sceSifGetReg(SIF_SUBADDR);
		sceSifSetReg(SIF_SYSREG_SUBADDR, (unsigned int)_data_table.iopbuf);
		sceSifSetReg(SIF_SYSREG_MAINADDR, (unsigned int)&_data_table);
	}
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

void
sceSifExitCmd(void)
{
	DisableDmac(5);
	RemoveDmacHandler(5, sif0_handleid[0]);
}
