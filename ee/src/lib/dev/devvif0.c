/*
 * devvif0.c -- dev-mode VIF0 control (libdev member devvif0.o).
 *
 * The dev VIF0 register file is the retail one plus dev extensions in
 * VIF0_STAT (stall bits 0x700, wait bits 0xc, dev processing state
 * 0x3000) and VIF0_FBRST bits 1-3.  sceDevVif0Sync() maps those to
 * 0 idle / 1 stalled / 2 waiting / 3 processing / 4.
 *
 * Reconstructed from the frozen 2.4/3.0.3 reference libdev.a
 * (devvif0.o is byte-identical between the two).  TOOL-vintage note:
 * the diag corpus (1999-2002, e.g. gstext.elf) carries an older
 * sceDevVif0Reset that writes FBRST=1 only, without the trailing
 * ERR=6 clear this version has (20B vs 40B); every other function is
 * the same size in both vintages.
 *
 * Open question (aap): the reference's trailing stores in Reset /
 * PutErr / GetErr sit IN the jr delay slot.  No SCE 2.x compiler
 * reproduces that from C with the volatile eeregs macros (reorg
 * refuses volatile slot-fills; non-volatile spellings get the address
 * constants folded into 16-bit offsets).  Per-function sizes, ref vs
 * ours: Reset 36/40, PutErr 32/36, GetErr 16/20 (all delay-slot
 * transposition), Continue 60/60 and Sync 80/80 byte-identical,
 * Pause 104/108 and GetCnd 384/388 scheduling-only, PutFifo 92/88
 * scheduling-only.  (2026-08-16 review: Pause/PutFifo had semantic
 * bugs -- wrong mode constant, wrong STAT mask -- now fixed.)
 */
#include <devvif0.h>
#include <eeregs.h>

static uint32_t sceDevVif0Sync(void)
{
	uint32_t stat = *VIF0_STAT;

	if (stat & 0x3) {
		if (stat & 0x700)
			return 1;
		if (stat & 0xc)
			return 2;
		return (stat & 0x3000) != 0 ? 3 : 4;
	}
	return 0;
}

void sceDevVif0Reset(void)
{
	*VIF0_FBRST = 1;
	*VIF0_ERR = 6;
}

int sceDevVif0Pause(int mode)
{
	int r = sceDevVif0Sync();

	if (r == 0)
		return 0;
	if (r == 1)
		return 0;
	if (mode == 0) {
		*VIF0_FBRST = 2;
	} else if (mode == 1) {
		/*
		 * The reference tests v1 == 1 here: the li v1,2 at the
		 * top of the mode==0 path sits in a branch delay slot
		 * and never executes on this path, so v1 still holds the
		 * 1 from the earlier sync check (rule 4b).  Pause(2)
		 * writes nothing; only 0 and 1 act.
		 */
		*VIF0_FBRST = 4;
	}
	return 1;
}

int sceDevVif0Continue(void)
{
	if (sceDevVif0Sync() != 1)
		return 0;
	*VIF0_FBRST = 8;
	return 1;
}

uint32_t sceDevVif0PutErr(int interrupt, int miss1, int miss2)
{
	uint32_t v = (uint32_t)interrupt |
		(uint32_t)miss1 << 1 |
		(uint32_t)miss2 << 2;

	*VIF0_ERR = v;
	return v;
}

uint32_t sceDevVif0GetErr(void)
{
	return *VIF0_ERR;
}

int sceDevVif0GetCnd(sceDevVif0Cnd *c)
{
	uint32_t cyc = *VIF0_CYCLE;

	if (sceDevVif0Sync() >= 2)
		return 0;
	c->row[0] = *VIF0_R0;
	c->row[1] = *VIF0_R1;
	c->row[2] = *VIF0_R2;
	c->row[3] = *VIF0_R3;
	c->col[0] = *VIF0_C0;
	c->col[1] = *VIF0_C1;
	c->col[2] = *VIF0_C2;
	c->col[3] = *VIF0_C3;
	c->mask = *VIF0_MASK;
	c->code = *VIF0_CODE;
	c->stat = *VIF0_STAT;
	c->itop = *VIF0_ITOP;
	c->itops = *VIF0_ITOPS;
	c->mark = *VIF0_MARK;
	c->num = *VIF0_NUM;
	c->error = *VIF0_ERR;
	c->cl = cyc;
	c->wl = cyc >> 8;
	c->cmod = *VIF0_MODE;
	return 1;
}

int sceDevVif0PutFifo(uint128_t *addr, int n)
{
	int i = 0;
	int cnt = n - 1;

	while (cnt != -1) {
		/* VIF0_STAT bit 28: keep pushing while the FIFO is NOT
		 * full (beqzl taken = mask bit clear = continue). */
		if ((*VIF0_STAT & 0x10000000) != 0)
			return i;
		*VIF0_FIFO = *addr;
		i++;
		addr++;
		cnt--;
	}
	return i;
}
