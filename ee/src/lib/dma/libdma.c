/*
 * libdma - reverse engineered from scelibs/libdma.o ("PsIIlibdma  3000").
 *
 * Object layout to compare against, for reference:
 *
 *   .data    __ps2_libinfo__ @0x00 (16), dch @0x10 (40)
 *   .rodata  "libdma: sync timeout\n" @0x00, isclr @0x18,
 *            ststbl @0x40, stdtbl @0x50, mfdtbl @0x60
 *   .bss     sceDmaCurrentEnv @0x00 (20)
 *   .text    WaitDma, WatchDma, CheckAddress, memclr, sceDmaGetChan,
 *            sceDmaReset, sceDmaPutEnv, sceDmaGetEnv, sceDmaPutStallAddr,
 *            sceDmaSend, sceDmaSendN, sceDmaSendI, sceDmaRecv, sceDmaRecvN,
 *            sceDmaRecvI, sceDmaSync, sceDmaWatch, sceDmaPause, sceDmaRestart
 */

#include <eekernel.h>

#include <libdma.h>

/*
 * The public header #undef's these at the end, so the library must carry its
 * own copies.  The exact spelling matters: writing MOD/DIR/STR as three
 * separate bitfield stores is what makes gcc fold them into a single
 * "and ~MOD / or const" pair on the non-volatile chcr word.
 */
#define setADR(v,x)	{if ((v)!=(void *)-1) (v)=(sceDmaTag *)(x);}
#define setQWC(v,x)	(v)=(x)
#define setCHCR(v,m,d)	(v).MOD=(m),(v).DIR=(d),(v).STR=1

/*
 * chcr is not declared volatile in sceDmaChan, but the busy-poll loops and
 * the pause/restart read-modify-writes access it as a volatile word.
 */
#define CHCR(d)		(*(volatile uint32_t *)&(d)->chcr)

#define TIMEOUT		0x1000000

/*
 * D_STAT bits to clear on reset: everything except the three SIF channels,
 * which belong to the kernel and are left running.
 */
#define KEEPCIS		(D_STAT_CIS5_M|D_STAT_CIS6_M|D_STAT_CIS7_M)
#define CLRCIS		(0x0000ffff & ~KEEPCIS)
#define CLRCIM		(0xffff0000 & ~(KEEPCIS<<16))

/*
 * The ERX library-info tag.  Nothing references it, so a compiler newer than
 * the SDK's drops it unless told to keep it -- and it has to stay, because it
 * is what identifies the module.
 */
#if defined(__GNUC__) && __GNUC__ >= 4
__attribute__((used))
#endif
static char __ps2_libinfo__[16] = "PsIIlibdma  3000";

/* channel register blocks, indexed by SCE_DMA_* -- global in the original */
sceDmaChan *dch[10] = {
	(sceDmaChan *)D0_CHCR,		/* SCE_DMA_VIF0    */
	(sceDmaChan *)D1_CHCR,		/* SCE_DMA_VIF1    */
	(sceDmaChan *)D2_CHCR,		/* SCE_DMA_GIF     */
	(sceDmaChan *)D3_CHCR,		/* SCE_DMA_fromIPU */
	(sceDmaChan *)D4_CHCR,		/* SCE_DMA_toIPU   */
	(sceDmaChan *)D5_CHCR,		/* SCE_DMA_SIF0    */
	(sceDmaChan *)D6_CHCR,		/* SCE_DMA_SIF1    */
	(sceDmaChan *)D7_CHCR,		/* SCE_DMA_SIF2    */
	(sceDmaChan *)D8_CHCR,		/* SCE_DMA_fromSPR */
	(sceDmaChan *)D9_CHCR		/* SCE_DMA_toSPR   */
};

/* which channels sceDmaReset() clears -- the SIF channels are left alone */
static const int isclr[10] = { 1, 1, 1, 1, 1, 0, 0, 0, 1, 1 };

/* channel id -> D_CTRL field encoding; 0 for channels that can't do it */
static const uint8_t ststbl[10] = { 0, 0, 0, 3, 0, 1, 0, 0, 2, 0 };
static const uint8_t stdtbl[10] = { 0, 1, 2, 0, 0, 0, 3, 0, 0, 0 };
static const uint8_t mfdtbl[10] = { 0, 2, 3, 0, 0, 0, 0, 0, 0, 0 };

static sceDmaEnv sceDmaCurrentEnv;

static void
WaitDma(sceDmaChan *d)
{
	int i = TIMEOUT;

	while (CHCR(d) & D_CHCR_STR_M)
		if (--i < 0) {
			scePrintf("libdma: sync timeout\n");
			sceDmaPause(d);
		}
}

static void
WatchDma(sceDmaChan *d, void *addr, int timeout)
{
	int i = timeout ? timeout : TIMEOUT;

	while (d->madr < addr)
		if (--i < 0) {
			scePrintf("libdma: sync timeout\n");
			sceDmaPause(d);
		}
}

/*
 * Scratchpad pointers (0x7xxxxxxx) become MADR values with the SPR bit set.
 */
static void *
CheckAddress(void *addr)
{
	if ((uint32_t)addr>>28 == 7)
		addr = (void *)(((uint32_t)addr & 0x0fffffff) | D_MADR_SPR_M);
	return addr;
}

static void
memclr(char *p, int n)
{
	while (n--)
		*p++ = 0;
}

sceDmaChan *
sceDmaGetChan(int id)
{
	if ((uint32_t)id < 10)
		return dch[id];
	return 0;
}

int
sceDmaReset(int mode)
{
	sceDmaEnv env;
	sceDmaChan *d;
	int dmae;
	int i;

	dmae = *D_CTRL & D_CTRL_DMAE_M;

	for (i = 0; i < 10; i++)
		if (isclr[i]) {
			d = dch[i];
			d->sadr = 0;
			CHCR(d) = 0;
			d->tadr = 0;
			d->madr = 0;
			d->as1 = 0;
			d->as0 = 0;
		}

	*D_STAT = CLRCIS;		/* clear status: write 1 clears */
	*D_STAT = *D_STAT & CLRCIM;	/* clear masks: write 1 toggles */

	memclr((char *)&env, sizeof env);
	sceDmaPutEnv(&env);

	if (mode == 1)
		*D_CTRL |= D_CTRL_DMAE_M;

	return dmae;
}

int
sceDmaPutEnv(sceDmaEnv *env)
{
	/*
	 * All five registers are read up front.  Only ctrl survives -- the
	 * other four are overwritten wholesale below, so these are dead reads
	 * that only exist because the registers are volatile.  They are in the
	 * original object, so they are kept here.
	 */
	uint32_t ctrl = *D_CTRL;
	uint32_t pcr  = *D_PCR;
	uint32_t sqwc = *D_SQWC;
	uint32_t rbor = *D_RBOR;
	uint32_t rbsr = *D_RBSR;

	if (env->sts >= 10)
		return -1;
	if (env->std >= 10)
		return -2;
	if (env->mfd >= 10)
		return -3;
	if (env->rcycle >= 7)
		return -4;

	ctrl = (ctrl & ~D_CTRL_STS_M) | (ststbl[env->sts] << D_CTRL_STS_O);
	ctrl = (ctrl & ~D_CTRL_STD_M) | (stdtbl[env->std] << D_CTRL_STD_O);
	ctrl = (ctrl & ~D_CTRL_MFD_M) | (mfdtbl[env->mfd] << D_CTRL_MFD_O);
	if (env->rcycle) {
		ctrl |= D_CTRL_RELE_M;
		/*
		 * NB: the original masks only two bits here (0x3<<8) although
		 * RCYC is three bits wide and rcycle-1 can reach 5.  Kept
		 * as-is; use D_CTRL_RCYC_M if you would rather fix it.
		 */
		ctrl = (ctrl & ~(0x03 << D_CTRL_RCYC_O))
		     | ((env->rcycle - 1) << D_CTRL_RCYC_O);
	} else
		ctrl &= ~D_CTRL_RELE_M;

	pcr  = (env->express << 16) | env->notify;
	sqwc = (env->tqwc << 16) | env->sqwc;
	rbor = (uint32_t)env->rbadr;
	rbsr = env->rbmsk;

	*D_CTRL = ctrl;
	*D_PCR  = pcr;
	*D_SQWC = sqwc;
	*D_RBOR = rbor;
	*D_RBSR = rbsr;

	sceDmaCurrentEnv = *env;
	return 0;
}

sceDmaEnv *
sceDmaGetEnv(sceDmaEnv *env)
{
	*env = sceDmaCurrentEnv;
	return env;
}

void *
sceDmaPutStallAddr(void *addr)
{
	void *old = (void *)*D_STADR;

	*D_STADR = (uint32_t)addr;
	return old;
}

void
sceDmaSend(sceDmaChan *d, void *tag)
{
	tag = CheckAddress(tag);
	WaitDma(d);
	setADR(d->tadr, tag);
	setQWC(d->qwc, 0);
	setCHCR(d->chcr, 1, 1);		/* chain, from memory */
}

void
sceDmaSendN(sceDmaChan *d, void *addr, int size)
{
	addr = CheckAddress(addr);
	WaitDma(d);
	setADR(d->madr, addr);
	setQWC(d->qwc, size);
	setCHCR(d->chcr, 0, 1);		/* normal, from memory */
}

void
sceDmaSendI(sceDmaChan *d, void *addr, int size)
{
	addr = CheckAddress(addr);
	WaitDma(d);
	setADR(d->madr, addr);
	setQWC(d->qwc, size);
	setCHCR(d->chcr, 2, 1);		/* interleave, from memory */
}

void
sceDmaRecv(sceDmaChan *d)
{
	WaitDma(d);
	setQWC(d->qwc, 0);
	setCHCR(d->chcr, 1, 0);		/* chain, to memory */
}

void
sceDmaRecvN(sceDmaChan *d, void *addr, int size)
{
	addr = CheckAddress(addr);
	WaitDma(d);
	setADR(d->madr, addr);
	setQWC(d->qwc, size);
	setCHCR(d->chcr, 0, 0);		/* normal, to memory */
}

void
sceDmaRecvI(sceDmaChan *d, void *addr, int size)
{
	addr = CheckAddress(addr);
	WaitDma(d);
	setADR(d->madr, addr);
	setQWC(d->qwc, size);
	setCHCR(d->chcr, 2, 0);		/* interleave, to memory */
}

/* NB: timeout is ignored -- WaitDma() always uses TIMEOUT */
int
sceDmaSync(sceDmaChan *d, int mode, int timeout)
{
	if (mode == 1)
		return d->chcr.STR;
	WaitDma(d);
	return 0;
}

int
sceDmaWatch(sceDmaChan *d, void *addr, int mode, int timeout)
{
	if (mode == 1)
		return d->madr < addr;
	WatchDma(d, addr, timeout);
	return 0;
}

uint32_t
sceDmaPause(sceDmaChan *d)
{
	uint32_t en, chcr;
	int intr;

	intr = DIntr();

	en = *D_ENABLER;
	if (!(en & D_ENABLER_CPND_M))
		*D_ENABLEW = en | D_ENABLEW_CPND_M;
	(void)*D_CTRL;			/* dummy read, lets the above settle */

	chcr = CHCR(d);
	CHCR(d) = chcr & ~D_CHCR_STR_M;

	*D_ENABLEW = en;

	if (intr)
		EIntr();

	return chcr;
}

int
sceDmaRestart(sceDmaChan *d, uint32_t chcr)
{
	uint32_t old = CHCR(d);

	CHCR(d) = chcr;
	return (old >> D_CHCR_STR_O) & 1;
}
