/*
 * libgraph - reverse engineered from scelibs/graph*.o ("PsIIlibgraph3000").
 *
 * The original library is one function per object file.  The functions here
 * come from:
 *
 *   graph001.o  sceGsResetGraph, sceGsGetGParam  (+ static gp)
 *   graph002.o  sceGsResetPath                   (+ static init_vif_regs)
 *   graph003.o  sceGsSetDefDispEnv (+ static checkModelVersion,
 *                                     _GetGsDxDyOffset)
 *   graph004.o  sceGsPutDispEnv
 *   graph005.o  sceGszbufaddr
 *   graph006.o  sceGsSetDefDrawEnv
 *   graph007.o  sceGsSetDefClear
 *   graph008.o  sceGsPutDrawEnv
 *   graph009.o  sceGsSetDefDBuff
 *   graph010.o  sceGsSwapDBuff
 *   graph011.o  sceGsSyncV
 *   graph012.o  sceGsSyncPath
 *   graph013.o  sceGsSetDefTexEnv
 *   graph014.o  sceGsSetDefAlphaEnv
 *   graph015.o  sceGsSetDefLoadImage
 *   graph016.o  sceGsSetDefStoreImage
 *   graph017.o  sceGsExecLoadImage
 *   graph018.o  sceGsExecStoreImage (+ static init_mp3)
 *   graph019.o  sceGsSyncVCallback
 *   graph020.o  sceGsPutIMR
 *   graph021.o  sceGsSetHalfOffset
 *   graph022.o  sceGsSetDefDrawEnv2
 *   graph023.o  sceGsSetDefClear2
 *   graph024.o  sceGsSetDefTexEnv2
 *   graph025.o  sceGsSetDefAlphaEnv2
 *   graph026.o  sceGsSetHalfOffset2
 *   graph027.o  sceGsSetDefDBuffDc
 *   graph028.o  sceGsSwapDBuffDc
 *   graph029.o  sceGsGetIMR
 *   graph030.o  isceGsPutIMR
 *   graph031.o  isceGsGetIMR
 *
 * Splitting this file along those lines is what it would take to match the
 * archive member for member; as one translation unit it only differs in
 * where things land.
 */

#include <eekernel.h>

#include <libgraph.h>

/*
 * Kernel entries used below.  These live in libkernl.a but are not declared
 * in any of the shipped ee*.h headers.  VSync2() really does return 64 bits
 * (a GS_CSR snapshot) -- sceGsSyncV() shifts it with dsra.
 */
extern int    VSync(void);
extern int64_t VSync2(void);
extern int    SetGsCrt(short inter, short omode, short ffmode);
extern uint64_t GsPutIMR(uint64_t imr);
extern uint64_t GsGetIMR(void);
extern uint64_t iGsPutIMR(uint64_t imr);
extern uint64_t iGsGetIMR(void);

/*
 * The GS register images in the packet structs are bitfield structs, so a
 * whole-register value has to go in through a word cast -- that is also what
 * makes each one a single sd, the way the original objects have it.
 */
#define GSREG(x)	(*(uint64_t *)&(x))

/*
 * VU control registers, reached with cfc2/ctc2.  If your gas wants the r5900
 * spelling instead of the plain number, use $vi28 / $vi29 here.
 */
#define getVuFbrst(x)	__asm__ __volatile__ ("cfc2 %0,$28" : "=r" (x))
#define putVuFbrst(x)	__asm__ __volatile__ ("ctc2 %0,$28" :: "r" (x))
#define VpuStat()	({ uint32_t __s; __asm__ __volatile__ ("cfc2 %0,$29" : "=r" (__s)); __s; })

#define SYNC()		__asm__ __volatile__ ("sync")
#define SYNCP()		__asm__ __volatile__ ("sync.p")

#define VU1_RESET	(0x01<<9)	/* RS1 in the VU FBRST register */
#define VU1_BUSY	(0x01<<8)	/* VBS1 in VPU_STAT             */

#define VIF1_BUSY	(VIF1_STAT_FQC_M|VIF1_STAT_VPS_M)

#define TIMEOUT		0x1000000

static char __ps2_libinfo__[16] = "PsIIlibgraph3000";

/*
 * mode 0 resets the GS and reprograms the CRT.
 * mode 1 only flushes the GS.
 * mode 5 reprograms the CRT but leaves the GS and the vsync callback alone.
 * Anything else does nothing at all.
 */
void
sceGsResetGraph(short mode, short inter, short omode, short ffmode)
{
	sceGsGParam *gp;

	switch (mode) {
	case 0:
		gp = sceGsGetGParam();
		*GS_CSR = GS_CSR_RESET_M;
		gp->sceGsInterMode = inter;
		gp->sceGsOutMode = omode;
		gp->sceGsVersion = (*GS_CSR >> GS_CSR_REV_O) & 0xff;
		GsPutIMR(0xff00);
		gp->sceGsFFMode = ffmode != 0;
		if (gp->sceGsVSCfunc) {
			DisableIntc(INTC_VBLANK_S);
			RemoveIntcHandler(INTC_VBLANK_S, gp->sceGsVSCid);
			gp->sceGsVSCid = 0;
			gp->sceGsVSCfunc = 0;
		}
		SetGsCrt(inter & 1, omode & 0xff, ffmode & 1);
		break;

	case 1:
		*GS_CSR = GS_CSR_FLUSH_M;
		break;

	case 5:
		gp = sceGsGetGParam();
		gp->sceGsInterMode = inter;
		gp->sceGsOutMode = omode;
		gp->sceGsVersion = (*GS_CSR >> GS_CSR_REV_O) & 0xff;
		gp->sceGsFFMode = ffmode != 0;
		SetGsCrt(inter & 1, omode & 0xff, ffmode & 1);
		break;
	}
}

sceGsGParam *
sceGsGetGParam(void)
{
	static sceGsGParam gp = {
		SCE_GS_INTERLACE,	/* sceGsInterMode */
		SCE_GS_NTSC,		/* sceGsOutMode   */
		SCE_GS_FRAME,		/* sceGsFFMode    */
		3,			/* sceGsVersion   */
		0,			/* sceGsVSCfunc   */
		0			/* sceGsVSCid     */
	};

	return &gp;
}

void
sceGsResetPath(void)
{
	/* two quadwords of VIFcodes, written straight into the VIF1 FIFO */
	static uint32_t init_vif_regs[8] __attribute__((aligned(16))) = {
		0x01000404,		/* STCYCL   cl=4, wl=4 */
		0x20000000,		/* STMASK              */
		0x00000000,		/*   mask = 0          */
		0x05000000,		/* STMOD    mode 0     */
		0x06000000,		/* MSKPATH3 mask 0     */
		0x03000000,		/* BASE     0          */
		0x02000000,		/* OFFSET   0          */
		0x04000000		/* ITOP     0          */
	};
	uint32_t fbrst;

	*VIF1_FBRST = VIF1_FBRST_RST_M;
	*VIF1_ERR = VIF1_ERR_ME0_M;
	SYNC();

	getVuFbrst(fbrst);
	fbrst |= VU1_RESET;
	putVuFbrst(fbrst);
	SYNCP();

	*VIF1_FIFO = *(uint128_t *)&init_vif_regs[0];
	*VIF1_FIFO = *(uint128_t *)&init_vif_regs[4];

	*GIF_CTRL = GIF_CTRL_RST_M;
}

/*
 * mode is not used.
 *
 * NB: the original only returns a value in interlaced mode -- the
 * non-interlaced paths fall off the end of the function and hand back
 * whatever VSync()/VSync2() happened to leave in v0.  Reproduced as-is; add
 * a "return 0;" at the end if you would rather have it defined.
 */
int
sceGsSyncV(int mode)
{
	sceGsGParam *gp = sceGsGetGParam();
	long csr;

	if (gp->sceGsVSCfunc == 0) {
		VSync();
		if (gp->sceGsInterMode == SCE_GS_INTERLACE)
			return (*GS_CSR >> GS_CSR_FIELD_O) & 1;
	} else {
		csr = VSync2();
		if (gp->sceGsInterMode == SCE_GS_INTERLACE)
			return (csr >> GS_CSR_FIELD_O) & 1;
	}
}

/*
 * mode 0 waits for everything on the GS path to drain and returns 0, or -1
 * after dumping the relevant registers if it gives up.  Any other mode just
 * samples the state and returns a bitmask.
 *
 * NB: timeout is not used, the limit is always TIMEOUT.  The counter is also
 * shared by all five loops rather than being reset for each one.
 */
int
sceGsSyncPath(int mode, uint16_t timeout)
{
	uint32_t i = 0;
	int ret;

	if (mode) {
		ret = 0;
		if (*D1_CHCR & D_CHCR_STR_M)
			ret |= 0x01;
		if (*D2_CHCR & D_CHCR_STR_M)
			ret |= 0x02;
		if (*VIF1_STAT & VIF1_BUSY)
			ret |= 0x04;
		if (VpuStat() & VU1_BUSY)
			ret |= 0x08;
		if (*GIF_STAT & GIF_STAT_APATH_M)
			ret |= 0x10;
		return ret;
	}

	while (*D1_CHCR & D_CHCR_STR_M)
		if (i++ > TIMEOUT) {
			scePrintf("sceGsSyncPath: DMA Ch.1 does not terminate\r\n");
			goto notdone;
		}
	while (*D2_CHCR & D_CHCR_STR_M)
		if (i++ > TIMEOUT) {
			scePrintf("sceGsSyncPath: DMA Ch.2 does not terminate\r\n");
			goto notdone;
		}
	while (*VIF1_STAT & VIF1_BUSY)
		if (i++ > TIMEOUT) {
			scePrintf("sceGsSyncPath: VIF1 does not terminate\r\n");
			goto notdone;
		}
	while (VpuStat() & VU1_BUSY)
		if (i++ > TIMEOUT) {
			scePrintf("sceGsSyncPath: VU1 does not terminate\r\n");
			goto notdone;
		}
	while (*GIF_STAT & GIF_STAT_APATH_M)
		if (i++ > TIMEOUT) {
			scePrintf("sceGsSyncPath: GIF does not terminate\r\n");
			goto notdone;
		}
	return 0;

notdone:
	scePrintf("\t<D1_CHCR=%08x:", *D1_CHCR);
	scePrintf("D1_TADR=%08x:", *D1_TADR);
	scePrintf("D1_MADR=%08x:", *D1_MADR);
	scePrintf("D1_QWC=%08x>\r\n", *D1_QWC);
	scePrintf("\t<D2_CHCR=%08x:", *D2_CHCR);
	scePrintf("D2_TADR=%08x:", *D2_TADR);
	scePrintf("D2_MADR=%08x:", *D2_MADR);
	scePrintf("D2_QWC=%08x>\r\n", *D2_QWC);
	scePrintf("\t<VIF1_STAT=%08x:", *VIF1_STAT);
	scePrintf("GIF_STAT=%08x>\r\n", *GIF_STAT);
	return -1;
}

/*
 * Fill in an alpha environment: ALPHA_1, PABE, TEXA and FBA_1.
 *
 * The blend function is the usual (Cs-Cd)*As+Cd.  Returns the number of GS
 * registers written, which is what the caller puts in the GIFtag NLOOP.
 */
int
sceGsSetDefAlphaEnv(sceGsAlphaEnv *ap, short pabe)
{
	GSREG(ap->alpha1) = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
	ap->alpha1addr = SCE_GS_ALPHA_1;
	GSREG(ap->pabe) = SCE_GS_SET_PABE(pabe);
	ap->pabeaddr = SCE_GS_PABE;
	GSREG(ap->texa) = SCE_GS_SET_TEXA(0x7f, 1, 0x81);
	ap->texaaddr = SCE_GS_TEXA;
	GSREG(ap->fba1) = SCE_GS_SET_FBA(0);
	ap->fba1addr = SCE_GS_FBA_1;
	SYNC();
	return 4;
}

/*
 * Derive XYOFFSET_1 from the scissor already in the draw environment, so that
 * (centerx, centery) lands in the middle of the drawing area.  Offsets are in
 * 1/16 pixel units, hence the *16.
 *
 * halfoff shifts Y down by half a pixel and Y only -- that is the correction
 * for drawing the second field in interlaced FIELD mode.
 */
void
sceGsSetHalfOffset(sceGsDrawEnv1 *draw, short centerx, short centery, short halfoff)
{
	uint32_t w = draw->scissor1.SCAX1 + 1;
	uint32_t h = draw->scissor1.SCAY1 + 1;
	long ofx = ((long)centerx - w / 2) * 16;
	long ofy = ((long)centery - h / 2) * 16;

	if (halfoff)
		ofy += 8;
	GSREG(draw->xyoffset1) = SCE_GS_SET_XYOFFSET(ofx, ofy);
}

/*
 * Point the GS at the other half of a double buffer.  disp[] is indexed by
 * id, but the draw environments are separate members, hence the branch.
 */
int
sceGsSwapDBuff(sceGsDBuff *db, int id)
{
	id &= 1;
	sceGsPutDispEnv(&db->disp[id]);
	if (id)
		return sceGsPutDrawEnv(&db->giftag1);
	return sceGsPutDrawEnv(&db->giftag0);
}

/*
 * IMR is the GS interrupt mask.  These are thin wrappers over the kernel
 * calls; the i-prefixed pair is for use from an interrupt handler.
 */
uint64_t
sceGsPutIMR(uint64_t imr)
{
	uint64_t old = GsGetIMR();

	GsPutIMR(imr);
	return old;
}

uint64_t
sceGsGetIMR(void)
{
	return GsGetIMR();
}

uint64_t
isceGsPutIMR(uint64_t imr)
{
	uint64_t old = iGsGetIMR();

	iGsPutIMR(imr);
	return old;
}

uint64_t
isceGsGetIMR(void)
{
	return iGsGetIMR();
}

/*
 * Load a display environment into the GS privileged registers.
 *
 * GS revision 1 is wired differently: it uses read circuit 1 rather than 2,
 * has no SMODE2 to program here, and its BGCOLOR sits at 0x120000c0 -- the
 * slot later taken by EXTDATA, once EXTBUF/EXTDATA/EXTWRITE were inserted and
 * pushed BGCOLOR out to 0x120000e0.
 */
#define GS_BGCOLOR_REV1	((volatile uint64_t *)(0x120000c0))

void
sceGsPutDispEnv(sceGsDispEnv *disp)
{
	sceGsGParam *gp = sceGsGetGParam();

	if (gp->sceGsVersion == 1) {
		*GS_PMODE = GSREG(disp->pmode);
		*GS_DISPFB1 = GSREG(disp->dispfb);
		*GS_DISPLAY1 = GSREG(disp->display);
		*GS_BGCOLOR_REV1 = GSREG(disp->bgcolor);
	} else {
		*GS_PMODE = GSREG(disp->pmode);
		*GS_SMODE2 = GSREG(disp->smode2);
		*GS_DISPFB2 = GSREG(disp->dispfb);
		*GS_DISPLAY2 = GSREG(disp->display);
		*GS_BGCOLOR = GSREG(disp->bgcolor);
	}
}

/*
 * Kick a GIF packet down DMA channel 2, waiting for any previous transfer to
 * drain first.  The packet is one GIFtag plus NLOOP quadwords.
 *
 * NB: the scratchpad test here is (addr & 0x70000000) == 0x70000000, which
 * ignores bit 31 -- libdma's CheckAddress() tests addr>>28 == 7 instead.
 */
int
sceGsPutDrawEnv(sceGifTag *giftag)
{
	uint32_t i = 0;
	uint32_t madr;

	while (*D2_CHCR & D_CHCR_STR_M)
		if (i++ > TIMEOUT) {
			scePrintf("sceGsPutDrawEnv: DMA Ch.2 does not terminate\r\n");
			return -1;
		}

	*D2_QWC = giftag->NLOOP + 1;

	madr = (uint32_t)giftag & 0x0fffffff;
	if (((uint32_t)giftag & 0x70000000) == 0x70000000)
		madr |= 0x80000000;		/* scratchpad */
	*D2_MADR = madr;

	*D2_CHCR = D_CHCR_STR_M | D_CHCR_DIR_M;
	return 0;
}

/*
 * Where the Z buffer goes: straight after the frame buffer, in GS page units.
 * A page is 64 pixels wide, and 32 or 64 lines tall depending on whether the
 * pixel format is 16-bit.
 *
 * Interlaced FIELD mode only stores half the lines, so the frame buffer takes
 * half the pages and the Z buffer starts twice as early.
 */
short
sceGszbufaddr(short psm, short w, short h)
{
	sceGsGParam *gp = sceGsGetGParam();
	int fbw = (w + 63) / 64;
	int hpage;

	if (psm & 2)
		hpage = (h + 63) / 64;
	else
		hpage = (h + 31) / 32;

	if (gp->sceGsInterMode == SCE_GS_INTERLACE
	 && gp->sceGsFFMode == SCE_GS_FIELD)
		return fbw * hpage;
	return fbw * hpage * 2;
}

/*
 * Build a default drawing environment: FRAME_1, ZBUF_1, XYOFFSET_1,
 * SCISSOR_1, PRMODECONT, COLCLAMP, DTHE and TEST_1 -- eight registers, which
 * is the return value.
 *
 * The GS drawing area is 4096x4096 with the visible window centred on it,
 * hence the 2048 origin.  Dithering is switched on for the 16-bit formats
 * (the ones with bit 1 set in psm), and with ztest off the Z buffer is left
 * write-masked and the depth test set to ALWAYS.
 */
int
sceGsSetDefDrawEnv(sceGsDrawEnv1 *draw, short psm, short w, short h,
                   short ztest, short zpsm)
{
	short zba;

	GSREG(draw->frame1) = SCE_GS_SET_FRAME(0, ((w + 63) >> 6) & 0x3f,
	                                       psm & 0xf, 0);
	draw->frame1addr = SCE_GS_FRAME_1;

	zba = sceGszbufaddr(psm, w, h);
	GSREG(draw->zbuf1) = SCE_GS_SET_ZBUF(zba, zpsm & 0xf, ztest ? 0 : 1);
	draw->zbuf1addr = SCE_GS_ZBUF_1;

	GSREG(draw->xyoffset1) = SCE_GS_SET_XYOFFSET((2048 - (w >> 1)) * 16,
	                                             (2048 - (h >> 1)) * 16);
	draw->xyoffset1addr = SCE_GS_XYOFFSET_1;

	GSREG(draw->scissor1) = SCE_GS_SET_SCISSOR(0, w - 1, 0, h - 1);
	draw->scissor1addr = SCE_GS_SCISSOR_1;

	draw->prmodecont.AC = 1;
	draw->prmodecontaddr = SCE_GS_PRMODECONT;

	draw->colclamp.CLAMP = 1;
	draw->colclampaddr = SCE_GS_COLCLAMP;

	draw->dthe.DTHE = (psm & 2) != 0;
	draw->dtheaddr = SCE_GS_DTHE;

	if (ztest)
		GSREG(draw->test1) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, ztest & 3);
	else
		GSREG(draw->test1) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	draw->test1addr = SCE_GS_TEST_1;

	SYNC();
	return 8;
}

/*
 * Build a screen-clear packet: a flat-shaded sprite covering (x,y)..(x+w,y+h)
 * at depth z, bracketed by TEST settings so the clear itself ignores the
 * depth test and the caller's test is restored afterwards.  Six registers.
 */
int
sceGsSetDefClear(sceGsClear *cp, short ztest, short x, short y, short w,
                 short h, uint8_t r, uint8_t g, uint8_t b, uint8_t a, uint32_t z)
{
	GSREG(cp->testa) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	cp->testaaddr = SCE_GS_TEST_1;

	GSREG(cp->prim) = SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0,0,0,0,0,0,0,0);
	cp->primaddr = SCE_GS_PRIM;

	GSREG(cp->rgbaq) = SCE_GS_SET_RGBAQ(r, g, b, a, 0x3f800000);
	cp->rgbaqaddr = SCE_GS_RGBAQ;

	GSREG(cp->xyz2a) = SCE_GS_SET_XYZ(x * 16, y * 16, z);
	cp->xyz2aaddr = SCE_GS_XYZ2;

	GSREG(cp->xyz2b) = SCE_GS_SET_XYZ((x + w) * 16, (y + h) * 16, z);
	cp->xyz2baddr = SCE_GS_XYZ2;

	if (ztest)
		GSREG(cp->testb) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, ztest & 3);
	else
		GSREG(cp->testb) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	cp->testbaddr = SCE_GS_TEST_1;

	SYNC();
	return 6;
}

/*
 * File I/O and atoi, used only by checkModelVersion() below.  Like the Gs*
 * calls these are in libkernl.a with no header to declare them.
 */
extern int sceOpen(const char *name, int flag);
extern int sceRead(int fd, void *buf, int n);
extern int sceClose(int fd);
extern int atoi(const char *s);

#define SCE_RDONLY	1

/*
 * True on consoles with a ROM newer than 2001-06-08 (the compare constant is
 * 0x1315670).  rom0:ROMVER reads like "0160EC20010704", so the last eight
 * characters are the build date -- hence indexing back 9 from the terminator.
 *
 * Read a byte at a time, which is what the original does.
 */
static int
checkModelVersion(void)
{
	char buf[256];
	char *p;
	int fd, len;

	if ((fd = sceOpen("rom0:ROMVER", SCE_RDONLY)) < 0)
		return -1;

	len = 0;
	p = buf;
	while (len < 256) {
		sceRead(fd, p, 1);
		if (*p == 0)
			break;
		p++;
		len++;
	}
	sceClose(fd);

	return 20010608 < atoi(&buf[len - 9]);
}

/*
 * Kernel syscall 128, which reports the display offset correction for the
 * non-TV output modes.  Only the first two outputs are ever used.
 *
 * The result is pinned to $2 so it survives: left to itself gcc fills the
 * return delay slot with a move of some junk register into v0, which quietly
 * destroys the syscall's return value.  The caller only wants the out
 * parameters, but that is not a reason to hand back garbage.
 *
 * Must not be inlined either, or the register-passed arguments break.  gcc 2.x
 * does not inline plain statics at -O2, so this is safe as configured; watch
 * it if you raise the optimisation level.
 */
static int
_GetGsDxDyOffset(int omode, int *dx, int *dy, int *p3, int *p4)
{
	register int ret __asm__("$2");

	__asm__ __volatile__ (
	"	li	$3, 128			\n"
	"	syscall				\n"
	: "=r" (ret) : : "$3");
	return ret;
}

/* DX and DY are masked to 12 bits on the way in, as the original does */
#define SETDISPLAY(dx, dy, magh, magv, dw, dh)				\
	(((uint64_t)(dx) & 0xfff) | (((uint64_t)(dy) & 0xfff) << 12)	|	\
	 ((uint64_t)(magh) << 23) | ((uint64_t)(magv) << 27)	|		\
	 ((uint64_t)(dw) << 32)   | ((uint64_t)(dh) << 44))

/*
 * Build a display environment for the current video mode.
 *
 * The horizontal magnification comes out of the fixed 2560-VCK line, so
 * MAGH+1 is 2560/w.  The DX/DY bases are the video timing origins and agree
 * with eestruct.h's SCE_GS_SET_DISPLAY_* macros: NTSC 636/50 interlaced and
 * 636/25 not, PAL 656/72 and 656/36.  DTV480P is not covered by those macros
 * and is handled separately, at MAGH 1 and double width.
 *
 * On the non-TV modes a newer console reports an extra offset correction
 * through syscall 128; on NTSC/PAL, or an older console, the correction is 0.
 */
void
sceGsSetDefDispEnv(sceGsDispEnv *disp, short psm, short w, short h,
                   short dx, short dy)
{
	sceGsGParam *gp = sceGsGetGParam();
	int off[4];
	int magh, dw, dh;

	off[0] = off[1] = off[2] = off[3] = 0;
	if (gp->sceGsOutMode != SCE_GS_NTSC && gp->sceGsOutMode != SCE_GS_PAL
	 && checkModelVersion())
		_GetGsDxDyOffset(gp->sceGsOutMode,
		                 &off[0], &off[1], &off[2], &off[3]);

	GSREG(disp->pmode) = SCE_GS_SET_PMODE(0, 1, 1, 1, 1, 0, 0);

	if (gp->sceGsInterMode == SCE_GS_NOINTERLACE)
		GSREG(disp->smode2) = SCE_GS_SET_SMODE2(0, 1, 0);
	else if (gp->sceGsFFMode)
		GSREG(disp->smode2) = SCE_GS_SET_SMODE2(1, 1, 0);
	else
		GSREG(disp->smode2) = SCE_GS_SET_SMODE2(1, 0, 0);

	GSREG(disp->dispfb) = SCE_GS_SET_DISPFB(0, ((w + 63) >> 6) & 0x3f,
	                                        psm & 0xf, 0, 0);

	switch (gp->sceGsOutMode) {
	case SCE_GS_NTSC:
		magh = (w + 2559) / w - 1;
		dw = (magh + 1) * w - 1;
		if (gp->sceGsInterMode == SCE_GS_INTERLACE) {
			dh = gp->sceGsFFMode ? h * 2 - 1 : h - 1;
			GSREG(disp->display) = SETDISPLAY(
			    dx * (magh + 1) + off[0] + 636,
			    dy + off[1] + 50, magh, 0, dw, dh);
		} else {
			GSREG(disp->display) = SETDISPLAY(
			    dx * (magh + 1) + off[0] + 636,
			    dy + off[1] + 25, magh, 0, dw, h - 1);
		}
		break;

	case SCE_GS_PAL:
		magh = (w + 2559) / w - 1;
		dw = (magh + 1) * w - 1;
		if (gp->sceGsInterMode == SCE_GS_INTERLACE) {
			dh = gp->sceGsFFMode ? h * 2 - 1 : h - 1;
			GSREG(disp->display) = SETDISPLAY(
			    dx * (magh + 1) + off[0] + 656,
			    dy + off[1] + 72, magh, 0, dw, dh);
		} else {
			GSREG(disp->display) = SETDISPLAY(
			    dx * (magh + 1) + off[0] + 656,
			    dy + off[1] + 36, magh, 0, dw, h - 1);
		}
		break;

	case SCE_GS_DTV480P:
		GSREG(disp->display) = SETDISPLAY(
		    ((720 - w) / 2) * 2 + off[0] + dx * 2 + 232,
		    dy + off[1] + 35, 1, 0, w * 2 - 1, h - 1);
		break;

	default:
		scePrintf("sceGsDefDispEnv: Not support displaymode for 0x%x!!\n",
		          gp->sceGsOutMode);
		break;
	}

	GSREG(disp->bgcolor) = 0;
}

/*
 * Install or remove the vertical-blank callback.  Returns the previous one.
 *
 * Passing 0 tears the handler down.  Passing a function replaces any handler
 * already installed -- note the removal is skipped when there was none, but
 * the teardown path removes unconditionally.
 */
int *
sceGsSyncVCallback(int (*func)(int))
{
	sceGsGParam *gp = sceGsGetGParam();
	int (*old)(int) = gp->sceGsVSCfunc;

	if (func == 0) {
		DisableIntc(INTC_VBLANK_S);
		RemoveIntcHandler(INTC_VBLANK_S, gp->sceGsVSCid);
		gp->sceGsVSCfunc = 0;
		gp->sceGsVSCid = 0;
	} else {
		if (old) {
			DisableIntc(INTC_VBLANK_S);
			RemoveIntcHandler(INTC_VBLANK_S, gp->sceGsVSCid);
		}
		gp->sceGsVSCfunc = func;
		gp->sceGsVSCid = AddIntcHandler(INTC_VBLANK_S, func, -1);
		EnableIntc(INTC_VBLANK_S);
	}
	return (int *)old;
}

/*
 * Build a texture environment: TEXFLUSH, TEX1_1, TEX0_1 and CLAMP_1.
 *
 * w and h are log2 sizes (they go straight into TW/TH).  TCC is forced on,
 * CLAMP is set to CLAMP/CLAMP, and the mag filter takes only the low bit of
 * filter while the min filter takes all three.
 *
 * When flush is 0 the packet still carries a texflush entry, but aimed at
 * register 0x7f, which does not exist -- so the write lands nowhere and the
 * flush is skipped without changing the packet's shape or NLOOP.
 */
#define GS_NOREG	0x7f

int
sceGsSetDefTexEnv(sceGsTexEnv *tp, short flush, short tbp0, short tbw,
                  short psm, short w, short h, short tfx, short cbp,
                  short cpsm, short cld, short filter)
{
	GSREG(tp->texflush) = 0;
	tp->texflushaddr = flush ? SCE_GS_TEXFLUSH : GS_NOREG;

	GSREG(tp->tex11) = SCE_GS_SET_TEX1(0, 0, filter & 1, filter, 0, 0, 0);
	tp->tex11addr = SCE_GS_TEX1_1;

	GSREG(tp->tex01) = SCE_GS_SET_TEX0(tbp0, tbw, psm, w, h, 1, tfx,
	                                   cbp, cpsm, 0, 0, cld);
	tp->tex01addr = SCE_GS_TEX0_1;

	GSREG(tp->clamp1) = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
	tp->clamp1addr = SCE_GS_CLAMP_1;

	SYNC();
	return 4;
}

/*
 * Assemble a complete double buffer: two display environments, two drawing
 * environments, two GIF tags, and optionally two screen-clear packets.
 *
 * Each half is one GIF packet: tag + 8 drawing registers, or 14 when the
 * clear is included (8 + SetDefClear's 6).  REGS0 is PACKED A+D throughout.
 *
 * The clear rectangle is in GS coordinates, so it is centred on 2048 to match
 * the XYOFFSET that SetDefDrawEnv programs.
 *
 * Finally buffer 1 is placed after buffer 0: disp[1] displays it and draw0
 * renders into it, so the two halves alternate.  In interlaced FIELD mode the
 * two fields share a single buffer, so that fixup is skipped.
 */
void
sceGsSetDefDBuff(sceGsDBuff *dp, short psm, short w, short h, short ztest,
                 short zpsm, short clear)
{
	sceGsGParam *gp = sceGsGetGParam();
	short zba;
	int nloop;

	sceGsSetDefDispEnv(&dp->disp[0], psm, w, h, 0, 0);
	sceGsSetDefDispEnv(&dp->disp[1], psm, w, h, 0, 0);

	sceGsSetDefDrawEnv(&dp->draw0, psm, w, h, ztest, zpsm);
	sceGsSetDefDrawEnv(&dp->draw1, psm, w, h, ztest, zpsm);

	if (clear) {
		sceGsSetDefClear(&dp->clear0, ztest, 2048 - (w >> 1),
		                 2048 - (h >> 1), w, h, 0, 0, 0, 0, 0);
		sceGsSetDefClear(&dp->clear1, ztest, 2048 - (w >> 1),
		                 2048 - (h >> 1), w, h, 0, 0, 0, 0, 0);
	}

	nloop = clear ? 14 : 8;

	SCE_GIF_CLEAR_TAG(&dp->giftag0);
	SCE_GIF_CLEAR_TAG(&dp->giftag1);

	dp->giftag0.NLOOP = nloop;
	dp->giftag0.EOP = 1;
	dp->giftag0.NREG = 1;
	dp->giftag0.REGS0 = SCE_GIF_PACKED_AD;

	dp->giftag1.NLOOP = nloop;
	dp->giftag1.EOP = 1;
	dp->giftag1.NREG = 1;
	dp->giftag1.REGS0 = SCE_GIF_PACKED_AD;

	zba = sceGszbufaddr(psm, w, h);
	if (!(gp->sceGsInterMode == SCE_GS_INTERLACE
	   && gp->sceGsFFMode == SCE_GS_FIELD)) {
		dp->disp[1].dispfb.FBP = zba / 2;
		dp->draw0.frame1.FBP = zba / 2;
	}
}

/*
 * Context-2 twins.  Each is its context-1 counterpart with the
 * context-dependent register addresses bumped; PRMODECONT, COLCLAMP, DTHE,
 * PABE and TEXA are shared between contexts and keep their addresses.
 */

int
sceGsSetDefDrawEnv2(sceGsDrawEnv2 *draw, short psm, short w, short h,
                    short ztest, short zpsm)
{
	short zba;

	GSREG(draw->frame2) = SCE_GS_SET_FRAME(0, ((w + 63) >> 6) & 0x3f,
	                                       psm & 0xf, 0);
	draw->frame2addr = SCE_GS_FRAME_2;

	zba = sceGszbufaddr(psm, w, h);
	GSREG(draw->zbuf2) = SCE_GS_SET_ZBUF(zba, zpsm & 0xf, ztest ? 0 : 1);
	draw->zbuf2addr = SCE_GS_ZBUF_2;

	GSREG(draw->xyoffset2) = SCE_GS_SET_XYOFFSET((2048 - (w >> 1)) * 16,
	                                             (2048 - (h >> 1)) * 16);
	draw->xyoffset2addr = SCE_GS_XYOFFSET_2;

	GSREG(draw->scissor2) = SCE_GS_SET_SCISSOR(0, w - 1, 0, h - 1);
	draw->scissor2addr = SCE_GS_SCISSOR_2;

	draw->prmodecont.AC = 1;
	draw->prmodecontaddr = SCE_GS_PRMODECONT;

	draw->colclamp.CLAMP = 1;
	draw->colclampaddr = SCE_GS_COLCLAMP;

	draw->dthe.DTHE = (psm & 2) != 0;
	draw->dtheaddr = SCE_GS_DTHE;

	if (ztest)
		GSREG(draw->test2) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, ztest & 3);
	else
		GSREG(draw->test2) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	draw->test2addr = SCE_GS_TEST_2;

	SYNC();
	return 8;
}

/* as sceGsSetDefClear, but TEST_2 and the sprite drawn in context 2 */
int
sceGsSetDefClear2(sceGsClear *cp, short ztest, short x, short y, short w,
                  short h, uint8_t r, uint8_t g, uint8_t b, uint8_t a, uint32_t z)
{
	GSREG(cp->testa) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	cp->testaaddr = SCE_GS_TEST_2;

	GSREG(cp->prim) = SCE_GS_SET_PRIM(SCE_GS_PRIM_SPRITE, 0,0,0,0,0,0, 1, 0);
	cp->primaddr = SCE_GS_PRIM;

	GSREG(cp->rgbaq) = SCE_GS_SET_RGBAQ(r, g, b, a, 0x3f800000);
	cp->rgbaqaddr = SCE_GS_RGBAQ;

	GSREG(cp->xyz2a) = SCE_GS_SET_XYZ(x * 16, y * 16, z);
	cp->xyz2aaddr = SCE_GS_XYZ2;

	GSREG(cp->xyz2b) = SCE_GS_SET_XYZ((x + w) * 16, (y + h) * 16, z);
	cp->xyz2baddr = SCE_GS_XYZ2;

	if (ztest)
		GSREG(cp->testb) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, ztest & 3);
	else
		GSREG(cp->testb) = SCE_GS_SET_TEST(0,0,0,0,0,0, 1, 1);
	cp->testbaddr = SCE_GS_TEST_2;

	SYNC();
	return 6;
}

int
sceGsSetDefTexEnv2(sceGsTexEnv2 *tp, short flush, short tbp0, short tbw,
                   short psm, short w, short h, short tfx, short cbp,
                   short cpsm, short cld, short filter)
{
	GSREG(tp->texflush) = 0;
	tp->texflushaddr = flush ? SCE_GS_TEXFLUSH : GS_NOREG;

	GSREG(tp->tex12) = SCE_GS_SET_TEX1(0, 0, filter & 1, filter, 0, 0, 0);
	tp->tex12addr = SCE_GS_TEX1_2;

	GSREG(tp->tex02) = SCE_GS_SET_TEX0(tbp0, tbw, psm, w, h, 1, tfx,
	                                   cbp, cpsm, 0, 0, cld);
	tp->tex02addr = SCE_GS_TEX0_2;

	GSREG(tp->clamp2) = SCE_GS_SET_CLAMP(1, 1, 0, 0, 0, 0);
	tp->clamp2addr = SCE_GS_CLAMP_2;

	SYNC();
	return 4;
}

int
sceGsSetDefAlphaEnv2(sceGsAlphaEnv2 *ap, short pabe)
{
	GSREG(ap->alpha2) = SCE_GS_SET_ALPHA(0, 1, 0, 1, 0);
	ap->alpha2addr = SCE_GS_ALPHA_2;
	GSREG(ap->pabe) = SCE_GS_SET_PABE(pabe);
	ap->pabeaddr = SCE_GS_PABE;
	GSREG(ap->texa) = SCE_GS_SET_TEXA(0x7f, 1, 0x81);
	ap->texaaddr = SCE_GS_TEXA;
	GSREG(ap->fba2) = SCE_GS_SET_FBA(0);
	ap->fba2addr = SCE_GS_FBA_2;
	SYNC();
	return 4;
}

/* identical arithmetic to sceGsSetHalfOffset, on the context-2 registers */
void
sceGsSetHalfOffset2(sceGsDrawEnv2 *draw, short centerx, short centery,
                    short halfoff)
{
	uint32_t w = draw->scissor2.SCAX1 + 1;
	uint32_t h = draw->scissor2.SCAY1 + 1;
	long ofx = ((long)centerx - w / 2) * 16;
	long ofy = ((long)centery - h / 2) * 16;

	if (halfoff)
		ofy += 8;
	GSREG(draw->xyoffset2) = SCE_GS_SET_XYOFFSET(ofx, ofy);
}

/* as sceGsSwapDBuff; the dual-context buffer just puts giftag1 further along */
int
sceGsSwapDBuffDc(sceGsDBuffDc *db, int id)
{
	id &= 1;
	sceGsPutDispEnv(&db->disp[id]);
	if (id)
		return sceGsPutDrawEnv(&db->giftag1);
	return sceGsPutDrawEnv(&db->giftag0);
}

/*
 * Physical address for a DMA MADR, with the scratchpad fixup.  Same test the
 * original inlines at each site: bits 28..30 all set means scratchpad, and
 * bit 31 is deliberately not looked at.
 */
#define GSMADR(p)							\
	((((uint32_t)(p) & 0x70000000) == 0x70000000)			\
	    ? ((((uint32_t)(p) & 0x0fffffff)) | 0x80000000)			\
	    : ((uint32_t)(p) & 0x0fffffff))

/*
 * Build a host->local image transfer packet: a GIF tag with four A+D
 * registers, then a second tag in IMAGE mode whose NLOOP is the pixel data
 * size in quadwords.  Returns the header size in quadwords (6), or 0 if the
 * image is too big for one transfer.
 *
 * The qword count depends on how many bits per pixel the format transfers --
 * note PSMT8H moves 8 bits and PSMT4HL/HH move 4, not 32.
 */
int
sceGsSetDefLoadImage(sceGsLoadImage *lp, short dbp, short dbw, short dpsm,
                     short x, short y, short w, short h)
{
	int qwc;

	switch (dpsm) {
	case SCE_GS_PSMCT32:
	case SCE_GS_PSMZ32:
		qwc = (w * h) >> 2;
		break;
	case SCE_GS_PSMCT24:
	case SCE_GS_PSMZ24:
		qwc = (w * h * 3) >> 4;
		break;
	case SCE_GS_PSMCT16:
	case SCE_GS_PSMCT16S:
	case SCE_GS_PSMZ16:
	case SCE_GS_PSMZ16S:
		qwc = (w * h) >> 3;
		break;
	case SCE_GS_PSMT8:
	case SCE_GS_PSMT8H:
		qwc = (w * h) >> 4;
		break;
	case SCE_GS_PSMT4:
	case SCE_GS_PSMT4HL:
	case SCE_GS_PSMT4HH:
		qwc = (w * h) >> 5;
		break;
	default:
		qwc = 0;
		break;
	}

	if (qwc > 32767) {
		scePrintf("sceGsSetDefLoadImage: too big size\r\n");
		return 0;
	}

	SCE_GIF_CLEAR_TAG(&lp->giftag0);
	SCE_GIF_CLEAR_TAG(&lp->giftag1);

	lp->giftag0.NLOOP = 4;
	lp->giftag0.NREG = 1;
	lp->giftag0.REGS0 = SCE_GIF_PACKED_AD;

	GSREG(lp->bitbltbuf) = SCE_GS_SET_BITBLTBUF(0, 0, 0, dbp, dbw, dpsm);
	lp->bitbltbufaddr = SCE_GS_BITBLTBUF;
	GSREG(lp->trxpos) = SCE_GS_SET_TRXPOS(0, 0, x, y, 0);
	lp->trxposaddr = SCE_GS_TRXPOS;
	GSREG(lp->trxreg) = SCE_GS_SET_TRXREG(w, h);
	lp->trxregaddr = SCE_GS_TRXREG;
	GSREG(lp->trxdir) = SCE_GS_SET_TRXDIR(0);	/* host -> local */
	lp->trxdiraddr = SCE_GS_TRXDIR;

	lp->giftag1.NLOOP = qwc & 0x7fff;
	lp->giftag1.EOP = 1;
	lp->giftag1.FLG = SCE_GIF_IMAGE;

	SYNC();
	return 6;
}

/*
 * Build a local->host image transfer packet.  This one goes out over PATH2, so
 * it starts with a quadword of VIFcodes that mask PATH3 and flush, then a
 * DIRECT of the six GIF quadwords.  FINISH is included so the caller can tell
 * when the GS has drained.  Returns the packet size in quadwords (7).
 */
int
sceGsSetDefStoreImage(sceGsStoreImage *sp, short sbp, short sbw, short spsm,
                      short x, short y, short w, short h)
{
	sp->vifcode[0] = 0x00000000;		/* NOP                  */
	sp->vifcode[1] = 0x06008000;		/* MSKPATH3, mask PATH3 */
	sp->vifcode[2] = 0x13000000;		/* FLUSHA               */
	sp->vifcode[3] = 0x50000006;		/* DIRECT, 6 quadwords  */

	SCE_GIF_CLEAR_TAG(&sp->giftag);
	sp->giftag.NLOOP = 5;
	sp->giftag.EOP = 1;
	sp->giftag.NREG = 1;
	sp->giftag.REGS0 = SCE_GIF_PACKED_AD;

	GSREG(sp->bitbltbuf) = SCE_GS_SET_BITBLTBUF(sbp, sbw, spsm, 0, 0, 0);
	sp->bitbltbufaddr = SCE_GS_BITBLTBUF;
	GSREG(sp->trxpos) = SCE_GS_SET_TRXPOS(x, y, 0, 0, 0);
	sp->trxposaddr = SCE_GS_TRXPOS;
	GSREG(sp->trxreg) = SCE_GS_SET_TRXREG(w, h);
	sp->trxregaddr = SCE_GS_TRXREG;
	GSREG(sp->finish) = 0;
	sp->finishaddr = SCE_GS_FINISH;
	GSREG(sp->trxdir) = SCE_GS_SET_TRXDIR(1);	/* local -> host */
	sp->trxdiraddr = SCE_GS_TRXDIR;

	SYNC();
	return 7;
}

/*
 * Send a load-image packet: first the 6-quadword header, then the pixel data
 * whose length was stashed in giftag1's NLOOP by sceGsSetDefLoadImage.
 *
 * The timeout counter is shared by both waits, as in sceGsSyncPath.
 */
int
sceGsExecLoadImage(sceGsLoadImage *lp, uint128_t *srcaddr)
{
	uint32_t i = 0;

	while (*D2_CHCR & D_CHCR_STR_M)
		if (i++ > TIMEOUT)
			goto notdone;

	*D2_QWC = 6;
	*D2_MADR = GSMADR(lp);
	*D2_CHCR = D_CHCR_STR_M | D_CHCR_DIR_M;

	while (*D2_CHCR & D_CHCR_STR_M)
		if (i++ > TIMEOUT)
			goto notdone;

	*D2_QWC = lp->giftag1.NLOOP;
	*D2_MADR = GSMADR(srcaddr);
	*D2_CHCR = D_CHCR_STR_M | D_CHCR_DIR_M;
	return 0;

notdone:
	scePrintf("sceGsExecLoadImage: DMA Ch.2 does not terminate\r\n");
	return -1;
}

/*
 * Run a local->host image transfer and copy the result into memory.
 *
 * The GS returns data through the VIF1 FIFO, padded out to whole pages, so the
 * byte count has to be split three ways:
 *
 *   bulk  whole 8-quadword groups, moved by DMA channel 1
 *   tail  0..7 leftover quadwords, read from the FIFO a quadword at a time
 *   rem   0..15 leftover bytes, read into a scratch quadword and copied out
 *   pad   quadwords of page padding to read and throw away
 *
 * When there is a partial quadword the transfer height is rounded up to a whole
 * page and TRXREG rewritten -- through the uncached mirror, so the DMA sees it.
 *
 * PATH3 was masked by sceGsSetDefStoreImage; init_mp3 unmasks it again at the
 * end, and on the GS-timeout path too.
 */
static uint32_t init_mp3[4] __attribute__((aligned(16))) = {
	0x06000000, 0, 0, 0		/* MSKPATH3, mask 0 */
};

int
sceGsExecStoreImage(sceGsStoreImage *sp, uint128_t *dstaddr)
{
	uint32_t i = 0;
	int bulk = 0, tail = 0, rem = 0, pad = 0;
	int w, h, psm, ph, bytes, qw;
	uint64_t imr;
	int j;

	w = sp->trxreg.RRW;
	h = sp->trxreg.RRH;
	psm = sp->bitbltbuf.SPSM;
	ph = h;

	switch (psm) {
	case SCE_GS_PSMCT32:
	case SCE_GS_PSMZ32:
		bytes = (w * h) << 2;
		qw = bytes >> 4;
		rem = bytes & 0xf;
		bulk = qw & ~7;
		tail = qw & 7;
		if (rem) {
			ph = (h + 3) & 0x1ffc;
			pad = ((w * ph) >> 2) - bulk - tail - 1;
		}
		break;
	case SCE_GS_PSMCT24:
	case SCE_GS_PSMZ24:
		bytes = w * h * 3;
		qw = bytes >> 4;
		rem = bytes & 0xf;
		bulk = qw & ~7;
		tail = qw & 7;
		if (rem) {
			ph = (h + 15) & 0x1ff0;
			pad = ((w * ph * 3) >> 4) - bulk - tail - 1;
		}
		break;
	case SCE_GS_PSMCT16:
	case SCE_GS_PSMCT16S:
	case SCE_GS_PSMZ16:
	case SCE_GS_PSMZ16S:
		bytes = (w * h) << 1;
		qw = bytes >> 4;
		rem = bytes & 0xf;
		bulk = qw & ~7;
		tail = qw & 7;
		if (rem) {
			ph = (h + 7) & ~7;
			pad = ((w * ph) >> 3) - bulk - tail - 1;
		}
		break;
	case SCE_GS_PSMT8:
	case SCE_GS_PSMT8H:
		bytes = w * h;
		qw = bytes >> 4;
		rem = bytes & 0xf;
		bulk = qw & ~7;
		tail = qw & 7;
		if (rem) {
			ph = (h + 7) & ~7;
			pad = ((w * ph) >> 4) - bulk - tail - 1;
		}
		break;
	case SCE_GS_PSMT4:
	case SCE_GS_PSMT4HL:
	case SCE_GS_PSMT4HH:
		qw = (w * h) >> 5;
		bytes = (w * h) >> 1;
		rem = bytes & 0xf;
		bulk = qw & ~7;
		tail = qw & 7;
		if (rem) {
			ph = (h + 7) & ~7;
			pad = ((w * ph) >> 5) - bulk - tail - 1;
		}
		break;
	}

	if (rem)
		*(volatile uint64_t *)((uint32_t)&sp->trxreg | 0x20000000) =
		    SCE_GS_SET_TRXREG(w, ph);

	/* send the packet down VIF1 */
	while (*D1_CHCR & D_CHCR_STR_M)
		if (i++ > TIMEOUT)
			goto ch1_stuck;

	imr = GsGetIMR();
	GsPutIMR(imr | 0x200);			/* mask the FINISH interrupt */
	*GS_CSR = GS_CSR_FINISH_M;		/* and clear it */

	*D1_QWC = 7;
	*D1_MADR = GSMADR(sp);
	*D1_CHCR = D_CHCR_STR_M | D_CHCR_DIR_M;

	while (*D1_CHCR & D_CHCR_STR_M)
		if (i++ > TIMEOUT)
			goto ch1_stuck;

	while (!(*GS_CSR & GS_CSR_FINISH_M))
		if (i++ > TIMEOUT)
			goto gs_stuck;

	/* turn the bus round: GS -> host */
	*VIF1_STAT = VIF1_STAT_FDR_M;
	*GS_BUSDIR = GS_BUSDIR_DIR_M;

	if (bulk) {
		*D1_QWC = bulk;
		*D1_MADR = GSMADR(dstaddr);
		*D1_CHCR = D_CHCR_STR_M;	/* to memory */
		while (*D1_CHCR & D_CHCR_STR_M)
			if (i++ > TIMEOUT)
				goto gsmem_stuck;
	}

	if (tail) {
		uint128_t *p = dstaddr + bulk;
		for (j = 0; j < tail; j++) {
			while (!(*VIF1_STAT & VIF1_STAT_FQC_M))
				if (i++ > TIMEOUT)
					goto vif1_starved;
			*p++ = *VIF1_FIFO;
		}
	}

	if (rem) {
		uint128_t buf[1];
		char *src, *dst;

		while (!(*VIF1_STAT & VIF1_STAT_FQC_M))
			if (i++ > TIMEOUT)
				goto vif1_starved;
		buf[0] = *VIF1_FIFO;

		src = (char *)buf;
		dst = (char *)(dstaddr + bulk + tail);
		for (j = 0; j < rem; j++)
			dst[j] = src[j];

		for (j = 0; j < pad; j++) {
			while (!(*VIF1_STAT & VIF1_STAT_FQC_M))
				if (i++ > TIMEOUT)
					goto vif1_starved;
			buf[0] = *VIF1_FIFO;	/* drained and discarded */
		}
	}

	*VIF1_STAT = 0;
	*GS_BUSDIR = 0;
	GsPutIMR(imr);
	*GS_CSR = GS_CSR_FINISH_M;
	*VIF1_FIFO = *(uint128_t *)init_mp3;
	return 0;

ch1_stuck:
	scePrintf("sceGsExecStoreImage: DMA Ch.1 does not terminate\r\n");
	return -1;

gs_stuck:
	scePrintf("sceGsExecStoreImage: GS does not terminate\r\n");
	*VIF1_FIFO = *(uint128_t *)init_mp3;
	return -1;

gsmem_stuck:
	scePrintf("sceGsExecStoreImage: DMA Ch.1 (GS->MEM) does not terminate\r\n");
	goto reset;

vif1_starved:
	scePrintf("sceGsExecStoreImage: Enough data does not reach VIF1\n");
reset:
	*GS_CSR = GS_CSR_FLUSH_M;
	*GS_BUSDIR = 0;
	*GIF_CTRL = GIF_CTRL_RST_M;
	*VIF1_FBRST = VIF1_FBRST_RST_M;
	return -1;
}

/*
 * As sceGsSetDefDBuff, but each half carries a context-1 and a context-2
 * drawing environment, so NLOOP is 16 (or 22 with the clear) and there are
 * three FBP fields to point at buffer 1.
 */
void
sceGsSetDefDBuffDc(sceGsDBuffDc *dp, short psm, short w, short h, short ztest,
                   short zpsm, short clear)
{
	sceGsGParam *gp = sceGsGetGParam();
	short zba;
	int nloop;

	sceGsSetDefDispEnv(&dp->disp[0], psm, w, h, 0, 0);
	sceGsSetDefDispEnv(&dp->disp[1], psm, w, h, 0, 0);

	sceGsSetDefDrawEnv(&dp->draw01, psm, w, h, ztest, zpsm);
	sceGsSetDefDrawEnv2(&dp->draw02, psm, w, h, ztest, zpsm);
	sceGsSetDefDrawEnv(&dp->draw11, psm, w, h, ztest, zpsm);
	sceGsSetDefDrawEnv2(&dp->draw12, psm, w, h, ztest, zpsm);

	if (clear) {
		sceGsSetDefClear(&dp->clear0, ztest, 2048 - (w >> 1),
		                 2048 - (h >> 1), w, h, 0, 0, 0, 0, 0);
		sceGsSetDefClear(&dp->clear1, ztest, 2048 - (w >> 1),
		                 2048 - (h >> 1), w, h, 0, 0, 0, 0, 0);
	}

	nloop = clear ? 22 : 16;

	SCE_GIF_CLEAR_TAG(&dp->giftag0);
	SCE_GIF_CLEAR_TAG(&dp->giftag1);

	dp->giftag0.NLOOP = nloop;
	dp->giftag0.EOP = 1;
	dp->giftag0.NREG = 1;
	dp->giftag0.REGS0 = SCE_GIF_PACKED_AD;

	dp->giftag1.NLOOP = nloop;
	dp->giftag1.EOP = 1;
	dp->giftag1.NREG = 1;
	dp->giftag1.REGS0 = SCE_GIF_PACKED_AD;

	zba = sceGszbufaddr(psm, w, h);
	if (!(gp->sceGsInterMode == SCE_GS_INTERLACE
	   && gp->sceGsFFMode == SCE_GS_FIELD)) {
		dp->disp[1].dispfb.FBP = zba / 2;
		dp->draw01.frame1.FBP = zba / 2;
		dp->draw02.frame2.FBP = zba / 2;
	}
}
