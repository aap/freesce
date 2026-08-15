/*
 * libgraph - graph003.o
 *
 * Reverse engineered from scelibs/graph003.o.
 */

#include "libgraph_i.h"

/*
 * File I/O and atoi, used only by checkModelVersion().  Like the Gs* calls
 * these are in libkernl.a with no header to declare them.
 */
extern int sceOpen(const char *name, int flag);
extern int sceRead(int fd, void *buf, int n);
extern int sceClose(int fd);
extern int atoi(const char *s);

#define SCE_RDONLY	1

/* DX and DY are masked to 12 bits on the way in, as the original does */
#define SETDISPLAY(dx, dy, magh, magv, dw, dh)				\
	(((uint64_t)(dx) & 0xfff) | (((uint64_t)(dy) & 0xfff) << 12)	|	\
	 ((uint64_t)(magh) << 23) | ((uint64_t)(magv) << 27)	|		\
	 ((uint64_t)(dw) << 32)   | ((uint64_t)(dh) << 44))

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
