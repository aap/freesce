/*
 * eestruct.h -- GS register layouts, GIFtag and DMA channel numbers.
 *
 * freesce replacement for the SDK header of the same name.  Where eeregs.h
 * describes registers the EE writes directly, this file describes the data
 * that travels to the GS: the register numbers used in a GIFtag A+D list,
 * macros that pack a value for each one, and bitfield structs overlaying the
 * same registers for code that would rather assign fields.
 *
 * Two spellings of the same thing, on purpose, because the SDK uses both:
 *
 *	sceGsFrame f;			SCE_GS_SET_FRAME(fbp, fbw, psm, 0)
 *	f.FBP = fbp;
 *
 * The macros all produce a uint64_t.  The SDK's produce a u_long, which is
 * the same 64 bits under its own compiler but would be half that under
 * ps2dev's n32 -- see the note at the top of eetypes.h.
 */

#ifndef _EESTRUCT_H_
#define _EESTRUCT_H_

#include <eetypes.h>

/* ------------------------------------------------------------------ *
 *  DMA channels							      *
 * ------------------------------------------------------------------ */

#ifndef SCE_DMA_VIF0
#define SCE_DMA_VIF0		0
#define SCE_DMA_VIF1		1
#define SCE_DMA_GIF		2
#define SCE_DMA_fromIPU		3
#define SCE_DMA_toIPU		4
#define SCE_DMA_SIF0		5
#define SCE_DMA_SIF1		6
#define SCE_DMA_SIF2		7
#define SCE_DMA_fromSPR		8
#define SCE_DMA_toSPR		9
#endif

/* ------------------------------------------------------------------ *
 *  GIFtag								      *
 * ------------------------------------------------------------------ */

/*
 * The quadword that heads every GIF transfer.
 *
 *	NLOOP	 0..14	 loop count
 *	EOP	15	 end of packet
 *	PRE	46	 apply PRIM below
 *	PRIM	47..57	 primitive to set
 *	FLG	58..59	 PACKED / REGLIST / IMAGE
 *	NREG	60..63	 number of register descriptors (0 means 16)
 *
 * The register descriptors themselves are the second 64 bits, four bits
 * each; a PACKED A+D list uses SCE_GIF_PACKED_AD for all of them and carries
 * the register number in each data quadword instead.
 */
#define SCE_GIF_SET_TAG(nloop, eop, pre, prim, flg, nreg)		\
	((uint64_t)(nloop)        | ((uint64_t)(eop)  << 15) |		\
	((uint64_t)(pre)  << 46)  | ((uint64_t)(prim) << 47) |		\
	((uint64_t)(flg)  << 58)  | ((uint64_t)(nreg) << 60))

#define SCE_GIF_CLEAR_TAG(tp)	(*(uint128_t *)(tp) = (uint128_t)0)

#define SCE_GIF_PACKED		0
#define SCE_GIF_REGLIST		1
#define SCE_GIF_IMAGE		2

/* register descriptor for a PACKED A+D transfer */
#define SCE_GIF_PACKED_AD	0x0e
#define SCE_GIF_PACKED_NOP	0x0f

/*
 * The GIFtag itself, and the quadword layouts of the PACKED formats.  The
 * REGS fields are the register descriptor list: REGS0 is the first, and NREG
 * of them are used.
 */
typedef struct {
	uint64_t NLOOP : 15;
	uint64_t EOP   :  1;
	uint64_t pad16 : 16;
	uint64_t id    : 14;
	uint64_t PRE   :  1;
	uint64_t PRIM  : 11;
	uint64_t FLG   :  2;
	uint64_t NREG  :  4;
	uint64_t REGS0  : 4;
	uint64_t REGS1  : 4;
	uint64_t REGS2  : 4;
	uint64_t REGS3  : 4;
	uint64_t REGS4  : 4;
	uint64_t REGS5  : 4;
	uint64_t REGS6  : 4;
	uint64_t REGS7  : 4;
	uint64_t REGS8  : 4;
	uint64_t REGS9  : 4;
	uint64_t REGS10 : 4;
	uint64_t REGS11 : 4;
	uint64_t REGS12 : 4;
	uint64_t REGS13 : 4;
	uint64_t REGS14 : 4;
	uint64_t REGS15 : 4;
} sceGifTag __attribute__((aligned(16)));

/* one quadword each, the PACKED-mode data formats */

typedef struct _sceGifPackRgbaq {
	uint32_t R;
	uint32_t G;
	uint32_t B;
	uint32_t A;
} sceGifPackRgbaq;

typedef struct _sceGifPackAd {
	uint64_t DATA;
	uint64_t ADDR;
} sceGifPackAd;

typedef struct _sceGifPackSt {
	float    S;
	float    T;
	float    Q;
	uint32_t pad96;
} sceGifPackSt;

typedef struct _sceGifPackUv {
	int      U;
	int      V;
	uint64_t pad64;
} sceGifPackUv;

typedef struct _sceGifPackXyzf {
	int      X;
	int      Y;
	uint32_t Z;
	uint32_t F      : 12;
	uint32_t pad108 :  3;
	uint32_t ADC    :  1;
	uint32_t pad112 : 16;
} sceGifPackXyzf;

typedef struct _sceGifPackXyz {
	int      X;
	int      Y;
	uint32_t Z;
	uint32_t pad96  : 15;
	uint32_t ADC    :  1;
	uint32_t pad112 : 16;
} sceGifPackXyz;

typedef struct _sceGifPackFog {
	uint32_t pad[3];
	uint32_t F;
} sceGifPackFog;

typedef struct _sceGifPackNop {
	uint64_t pad[2];
} sceGifPackNop;

/* ------------------------------------------------------------------ *
 *  VIFcodes                                                           *
 * ------------------------------------------------------------------ */

/*
 * A VIFcode is one 32-bit word at the head of a VIF packet:
 *
 *	31   30        24 23     16 15               0
 *	+---+------------+---------+-----------------+
 *	|IRQ|    CMD     |   NUM   |    IMMEDIATE    |
 *	+---+------------+---------+-----------------+
 *
 * IRQ raises an interrupt when the code is reached.  Everything below is
 * that one layout with the command filled in, so they are all written in
 * terms of SET_CODE rather than repeating the shifts.
 *
 * VIF0 has no double buffer, no path to the GIF and no reverse direction,
 * so OFFSET, BASE, MSKPATH3, FLUSH, FLUSHA, MSCALF, DIRECT, DIRECTHL and
 * UNPACKR are VIF1 only.
 */

#define SCE_VIF0_SET_CODE(immediate, num, cmd, irq)			\
	((uint32_t)(immediate)   | ((uint32_t)(num) << 16) |		\
	((uint32_t)(cmd) << 24)  | ((uint32_t)(irq) << 31))

#define SCE_VIF1_SET_CODE(immediate, num, cmd, irq)			\
	SCE_VIF0_SET_CODE(immediate, num, cmd, irq)

#define SCE_VIF0_SET_NOP(irq)	\
	SCE_VIF0_SET_CODE(0, 0, 0x00, irq)
#define SCE_VIF0_SET_STCYCL(wl, cl, irq)	\
	SCE_VIF0_SET_CODE((cl) | ((wl) << 8), 0, 0x01, irq)
#define SCE_VIF0_SET_ITOP(itop, irq)	\
	SCE_VIF0_SET_CODE(itop, 0, 0x04, irq)
#define SCE_VIF0_SET_STMOD(stmod, irq)	\
	SCE_VIF0_SET_CODE(stmod, 0, 0x05, irq)
#define SCE_VIF0_SET_MARK(mark, irq)	\
	SCE_VIF0_SET_CODE(mark, 0, 0x07, irq)
#define SCE_VIF0_SET_FLUSHE(irq)	\
	SCE_VIF0_SET_CODE(0, 0, 0x10, irq)
#define SCE_VIF0_SET_MSCAL(vuaddr, irq)	\
	SCE_VIF0_SET_CODE(vuaddr, 0, 0x14, irq)
#define SCE_VIF0_SET_MSCNT(irq)	\
	SCE_VIF0_SET_CODE(0, 0, 0x17, irq)
#define SCE_VIF0_SET_STMASK(irq)	\
	SCE_VIF0_SET_CODE(0, 0, 0x20, irq)
#define SCE_VIF0_SET_STROW(irq)	\
	SCE_VIF0_SET_CODE(0, 0, 0x30, irq)
#define SCE_VIF0_SET_STCOL(irq)	\
	SCE_VIF0_SET_CODE(0, 0, 0x31, irq)
#define SCE_VIF0_SET_MPG(vuaddr, num, irq)	\
	SCE_VIF0_SET_CODE(vuaddr, num, 0x4a, irq)
#define SCE_VIF0_SET_UNPACK(vuaddr, num, cmd, irq)	\
	SCE_VIF0_SET_CODE(vuaddr, num, 0x60 | (cmd), irq)

#define SCE_VIF1_SET_NOP(irq)	\
	SCE_VIF1_SET_CODE(0, 0, 0x00, irq)
#define SCE_VIF1_SET_STCYCL(wl, cl, irq)	\
	SCE_VIF1_SET_CODE((cl) | ((wl) << 8), 0, 0x01, irq)
#define SCE_VIF1_SET_ITOP(itop, irq)	\
	SCE_VIF1_SET_CODE(itop, 0, 0x04, irq)
#define SCE_VIF1_SET_STMOD(stmod, irq)	\
	SCE_VIF1_SET_CODE(stmod, 0, 0x05, irq)
#define SCE_VIF1_SET_MARK(mark, irq)	\
	SCE_VIF1_SET_CODE(mark, 0, 0x07, irq)
#define SCE_VIF1_SET_FLUSHE(irq)	\
	SCE_VIF1_SET_CODE(0, 0, 0x10, irq)
#define SCE_VIF1_SET_MSCAL(vuaddr, irq)	\
	SCE_VIF1_SET_CODE(vuaddr, 0, 0x14, irq)
#define SCE_VIF1_SET_MSCNT(irq)	\
	SCE_VIF1_SET_CODE(0, 0, 0x17, irq)
#define SCE_VIF1_SET_STMASK(irq)	\
	SCE_VIF1_SET_CODE(0, 0, 0x20, irq)
#define SCE_VIF1_SET_STROW(irq)	\
	SCE_VIF1_SET_CODE(0, 0, 0x30, irq)
#define SCE_VIF1_SET_STCOL(irq)	\
	SCE_VIF1_SET_CODE(0, 0, 0x31, irq)
#define SCE_VIF1_SET_MPG(vuaddr, num, irq)	\
	SCE_VIF1_SET_CODE(vuaddr, num, 0x4a, irq)
#define SCE_VIF1_SET_UNPACK(vuaddr, num, cmd, irq)	\
	SCE_VIF1_SET_CODE(vuaddr, num, 0x60 | (cmd), irq)

#define SCE_VIF1_SET_OFFSET(offset, irq)	\
	SCE_VIF1_SET_CODE(offset, 0, 0x02, irq)
#define SCE_VIF1_SET_BASE(base, irq)	\
	SCE_VIF1_SET_CODE(base, 0, 0x03, irq)
#define SCE_VIF1_SET_MSKPATH3(msk, irq)	\
	SCE_VIF1_SET_CODE(msk, 0, 0x06, irq)
#define SCE_VIF1_SET_FLUSH(irq)	\
	SCE_VIF1_SET_CODE(0, 0, 0x11, irq)
#define SCE_VIF1_SET_FLUSHA(irq)	\
	SCE_VIF1_SET_CODE(0, 0, 0x13, irq)
#define SCE_VIF1_SET_MSCALF(vuaddr, irq)	\
	SCE_VIF1_SET_CODE(vuaddr, 0, 0x15, irq)
#define SCE_VIF1_SET_DIRECT(count, irq)	\
	SCE_VIF1_SET_CODE(count, 0, 0x50, irq)
#define SCE_VIF1_SET_DIRECTHL(count, irq)	\
	SCE_VIF1_SET_CODE(count, 0, 0x51, irq)
#define SCE_VIF1_SET_UNPACKR(vuaddr, num, cmd, irq)	\
	SCE_VIF1_SET_CODE((vuaddr) | 0x8000, num, 0x60 | (cmd), irq)

/* ------------------------------------------------------------------ *
 *  GS register numbers						      *
 * ------------------------------------------------------------------ */

/* vertex */
#define SCE_GS_PRIM		0x00
#define SCE_GS_RGBAQ		0x01
#define SCE_GS_ST		0x02
#define SCE_GS_UV		0x03
#define SCE_GS_XYZF2		0x04
#define SCE_GS_XYZ2		0x05
#define SCE_GS_FOG		0x0a
#define SCE_GS_XYZF3		0x0c
#define SCE_GS_XYZ3		0x0d

/* primitive attributes */
#define SCE_GS_PRMODECONT	0x1a
#define SCE_GS_PRMODE		0x1b

/* texture */
#define SCE_GS_TEX0_1		0x06
#define SCE_GS_TEX0_2		0x07
#define SCE_GS_TEX1_1		0x14
#define SCE_GS_TEX1_2		0x15
#define SCE_GS_TEX2_1		0x16
#define SCE_GS_TEX2_2		0x17
#define SCE_GS_TEXCLUT		0x1c
#define SCE_GS_SCANMSK		0x22
#define SCE_GS_MIPTBP1_1	0x34
#define SCE_GS_MIPTBP1_2	0x35
#define SCE_GS_MIPTBP2_1	0x36
#define SCE_GS_MIPTBP2_2	0x37
#define SCE_GS_CLAMP_1		0x08
#define SCE_GS_CLAMP_2		0x09
#define SCE_GS_TEXA		0x3b
#define SCE_GS_FOGCOL		0x3d
#define SCE_GS_TEXFLUSH		0x3f

/* per-pixel tests and buffers */
#define SCE_GS_SCISSOR_1	0x40
#define SCE_GS_SCISSOR_2	0x41
#define SCE_GS_ALPHA_1		0x42
#define SCE_GS_ALPHA_2		0x43
#define SCE_GS_DIMX		0x44
#define SCE_GS_DTHE		0x45
#define SCE_GS_COLCLAMP		0x46
#define SCE_GS_TEST_1		0x47
#define SCE_GS_TEST_2		0x48
#define SCE_GS_PABE		0x49
#define SCE_GS_FBA_1		0x4a
#define SCE_GS_FBA_2		0x4b
#define SCE_GS_FRAME_1		0x4c
#define SCE_GS_FRAME_2		0x4d
#define SCE_GS_ZBUF_1		0x4e
#define SCE_GS_ZBUF_2		0x4f
#define SCE_GS_XYOFFSET_1	0x18
#define SCE_GS_XYOFFSET_2	0x19

/* transmission */
#define SCE_GS_BITBLTBUF	0x50
#define SCE_GS_TRXPOS		0x51
#define SCE_GS_TRXREG		0x52
#define SCE_GS_TRXDIR		0x53
#define SCE_GS_HWREG		0x54

/* synchronisation */
#define SCE_GS_SIGNAL		0x60
#define SCE_GS_FINISH		0x61
#define SCE_GS_LABEL		0x62

/* writing here does nothing, which makes it a useful pad */
#define SCE_GS_NOP		0x7f

/* ------------------------------------------------------------------ *
 *  GS register value macros					      *
 * ------------------------------------------------------------------ */

#define SCE_GS_SET_ALPHA(a, b, c, d, fix)				\
	((uint64_t)(a)        | ((uint64_t)(b) << 2) |			\
	((uint64_t)(c) << 4)  | ((uint64_t)(d) << 6) |			\
	((uint64_t)(fix) << 32))
#define SCE_GS_SET_ALPHA_1	SCE_GS_SET_ALPHA
#define SCE_GS_SET_ALPHA_2	SCE_GS_SET_ALPHA

#define SCE_GS_SET_BITBLTBUF(sbp, sbw, spsm, dbp, dbw, dpsm)		\
	((uint64_t)(sbp)         | ((uint64_t)(sbw) << 16) |		\
	((uint64_t)(spsm) << 24) | ((uint64_t)(dbp) << 32) |		\
	((uint64_t)(dbw) << 48)  | ((uint64_t)(dpsm) << 56))

#define SCE_GS_SET_CLAMP(wms, wmt, minu, maxu, minv, maxv)		\
	((uint64_t)(wms)         | ((uint64_t)(wmt) << 2)  |		\
	((uint64_t)(minu) << 4)  | ((uint64_t)(maxu) << 14) |		\
	((uint64_t)(minv) << 24) | ((uint64_t)(maxv) << 34))
#define SCE_GS_SET_CLAMP_1	SCE_GS_SET_CLAMP
#define SCE_GS_SET_CLAMP_2	SCE_GS_SET_CLAMP

#define SCE_GS_SET_COLCLAMP(clamp)	((uint64_t)(clamp))

/* sixteen signed 3-bit entries of the 4x4 dither matrix, 4 bits apart */
#define SCE_GS_SET_DIMX(dm00, dm01, dm02, dm03, dm10, dm11, dm12, dm13,	\
			dm20, dm21, dm22, dm23, dm30, dm31, dm32, dm33)	\
	((uint64_t)(dm00)        | ((uint64_t)(dm01) <<  4) |		\
	((uint64_t)(dm02) <<  8) | ((uint64_t)(dm03) << 12) |		\
	((uint64_t)(dm10) << 16) | ((uint64_t)(dm11) << 20) |		\
	((uint64_t)(dm12) << 24) | ((uint64_t)(dm13) << 28) |		\
	((uint64_t)(dm20) << 32) | ((uint64_t)(dm21) << 36) |		\
	((uint64_t)(dm22) << 40) | ((uint64_t)(dm23) << 44) |		\
	((uint64_t)(dm30) << 48) | ((uint64_t)(dm31) << 52) |		\
	((uint64_t)(dm32) << 56) | ((uint64_t)(dm33) << 60))

#define SCE_GS_SET_DTHE(dthe)		((uint64_t)(dthe))

#define SCE_GS_SET_FBA(fba)		((uint64_t)(fba))
#define SCE_GS_SET_FBA_1	SCE_GS_SET_FBA
#define SCE_GS_SET_FBA_2	SCE_GS_SET_FBA

#define SCE_GS_SET_FOG(f)		((uint64_t)(f) << 56)

#define SCE_GS_SET_FOGCOL(fcr, fcg, fcb)				\
	((uint64_t)(fcr) | ((uint64_t)(fcg) << 8) | ((uint64_t)(fcb) << 16))

#define SCE_GS_SET_FRAME(fbp, fbw, psm, fbmask)				\
	((uint64_t)(fbp)        | ((uint64_t)(fbw) << 16) |		\
	((uint64_t)(psm) << 24) | ((uint64_t)(fbmask) << 32))
#define SCE_GS_SET_FRAME_1	SCE_GS_SET_FRAME
#define SCE_GS_SET_FRAME_2	SCE_GS_SET_FRAME

#define SCE_GS_SET_LABEL(id, idmsk)					\
	((uint64_t)(id) | ((uint64_t)(idmsk) << 32))

#define SCE_GS_SET_MIPTBP1(tbp1, tbw1, tbp2, tbw2, tbp3, tbw3)		\
	((uint64_t)(tbp1)        | ((uint64_t)(tbw1) << 14) |		\
	((uint64_t)(tbp2) << 20) | ((uint64_t)(tbw2) << 34) |		\
	((uint64_t)(tbp3) << 40) | ((uint64_t)(tbw3) << 54))
#define SCE_GS_SET_MIPTBP1_1	SCE_GS_SET_MIPTBP1
#define SCE_GS_SET_MIPTBP1_2	SCE_GS_SET_MIPTBP1

#define SCE_GS_SET_MIPTBP2(tbp4, tbw4, tbp5, tbw5, tbp6, tbw6)		\
	((uint64_t)(tbp4)        | ((uint64_t)(tbw4) << 14) |		\
	((uint64_t)(tbp5) << 20) | ((uint64_t)(tbw5) << 34) |		\
	((uint64_t)(tbp6) << 40) | ((uint64_t)(tbw6) << 54))
#define SCE_GS_SET_MIPTBP2_1	SCE_GS_SET_MIPTBP2
#define SCE_GS_SET_MIPTBP2_2	SCE_GS_SET_MIPTBP2

#define SCE_GS_SET_PABE(pabe)		((uint64_t)(pabe))

#define SCE_GS_SET_PRIM(prim, iip, tme, fge, abe, aa1, fst, ctxt, fix)	\
	((uint64_t)(prim)       | ((uint64_t)(iip) << 3) |		\
	((uint64_t)(tme) << 4)  | ((uint64_t)(fge) << 5) |		\
	((uint64_t)(abe) << 6)  | ((uint64_t)(aa1) << 7) |		\
	((uint64_t)(fst) << 8)  | ((uint64_t)(ctxt) << 9) |		\
	((uint64_t)(fix) << 10))

/* same layout as PRIM, minus the primitive itself */
#define SCE_GS_SET_PRMODE(iip, tme, fge, abe, aa1, fst, ctxt, fix)	\
	(((uint64_t)(iip) << 3) | ((uint64_t)(tme) << 4) |		\
	((uint64_t)(fge) << 5)  | ((uint64_t)(abe) << 6) |		\
	((uint64_t)(aa1) << 7)  | ((uint64_t)(fst) << 8) |		\
	((uint64_t)(ctxt) << 9) | ((uint64_t)(fix) << 10))

#define SCE_GS_SET_PRMODECONT(ac)	((uint64_t)(ac))

#define SCE_GS_SET_RGBAQ(r, g, b, a, q)					\
	((uint64_t)(r)        | ((uint64_t)(g) << 8) |			\
	((uint64_t)(b) << 16) | ((uint64_t)(a) << 24) |			\
	((uint64_t)(q) << 32))

#define SCE_GS_SET_SCANMSK(msk)		((uint64_t)(msk))

#define SCE_GS_SET_SCISSOR(scax0, scax1, scay0, scay1)			\
	((uint64_t)(scax0)        | ((uint64_t)(scax1) << 16) |		\
	((uint64_t)(scay0) << 32) | ((uint64_t)(scay1) << 48))
#define SCE_GS_SET_SCISSOR_1	SCE_GS_SET_SCISSOR
#define SCE_GS_SET_SCISSOR_2	SCE_GS_SET_SCISSOR

#define SCE_GS_SET_SIGNAL(id, idmsk)					\
	((uint64_t)(id) | ((uint64_t)(idmsk) << 32))

#define SCE_GS_SET_ST(s, t)	((uint64_t)(s) | ((uint64_t)(t) << 32))

#define SCE_GS_SET_TEST(ate, atst, aref, afail, date, datm, zte, ztst)	\
	((uint64_t)(ate)         | ((uint64_t)(atst) << 1)  |		\
	((uint64_t)(aref) << 4)  | ((uint64_t)(afail) << 12) |		\
	((uint64_t)(date) << 14) | ((uint64_t)(datm) << 15) |		\
	((uint64_t)(zte) << 16)  | ((uint64_t)(ztst) << 17))
#define SCE_GS_SET_TEST_1	SCE_GS_SET_TEST
#define SCE_GS_SET_TEST_2	SCE_GS_SET_TEST

#define SCE_GS_SET_TEX0(tbp, tbw, psm, tw, th, tcc, tfx,		\
			cbp, cpsm, csm, csa, cld)			\
	((uint64_t)(tbp)         | ((uint64_t)(tbw) << 14) |		\
	((uint64_t)(psm) << 20)  | ((uint64_t)(tw) << 26) |		\
	((uint64_t)(th) << 30)   | ((uint64_t)(tcc) << 34) |		\
	((uint64_t)(tfx) << 35)  | ((uint64_t)(cbp) << 37) |		\
	((uint64_t)(cpsm) << 51) | ((uint64_t)(csm) << 55) |		\
	((uint64_t)(csa) << 56)  | ((uint64_t)(cld) << 61))
#define SCE_GS_SET_TEX0_1	SCE_GS_SET_TEX0
#define SCE_GS_SET_TEX0_2	SCE_GS_SET_TEX0

#define SCE_GS_SET_TEX1(lcm, mxl, mmag, mmin, mtba, l, k)		\
	((uint64_t)(lcm)         | ((uint64_t)(mxl) << 2) |		\
	((uint64_t)(mmag) << 5)  | ((uint64_t)(mmin) << 6) |		\
	((uint64_t)(mtba) << 9)  | ((uint64_t)(l) << 19) |		\
	((uint64_t)(k) << 32))
#define SCE_GS_SET_TEX1_1	SCE_GS_SET_TEX1
#define SCE_GS_SET_TEX1_2	SCE_GS_SET_TEX1

#define SCE_GS_SET_TEX2(psm, cbp, cpsm, csm, csa, cld)			\
	(((uint64_t)(psm) << 20) | ((uint64_t)(cbp) << 37) |		\
	((uint64_t)(cpsm) << 51) | ((uint64_t)(csm) << 55) |		\
	((uint64_t)(csa) << 56)  | ((uint64_t)(cld) << 61))
#define SCE_GS_SET_TEX2_1	SCE_GS_SET_TEX2
#define SCE_GS_SET_TEX2_2	SCE_GS_SET_TEX2

#define SCE_GS_SET_TEXA(ta0, aem, ta1)					\
	((uint64_t)(ta0) | ((uint64_t)(aem) << 15) | ((uint64_t)(ta1) << 32))

#define SCE_GS_SET_TEXCLUT(cbw, cou, cov)				\
	((uint64_t)(cbw) | ((uint64_t)(cou) << 6) | ((uint64_t)(cov) << 12))

#define SCE_GS_SET_TRXDIR(xdr)		((uint64_t)(xdr))

#define SCE_GS_SET_TRXPOS(ssax, ssay, dsax, dsay, dir)			\
	((uint64_t)(ssax)        | ((uint64_t)(ssay) << 16) |		\
	((uint64_t)(dsax) << 32) | ((uint64_t)(dsay) << 48) |		\
	((uint64_t)(dir) << 59))

#define SCE_GS_SET_TRXREG(rrw, rrh)					\
	((uint64_t)(rrw) | ((uint64_t)(rrh) << 32))

#define SCE_GS_SET_UV(u, v)	((uint64_t)(u) | ((uint64_t)(v) << 16))

#define SCE_GS_SET_XYOFFSET(ofx, ofy)					\
	((uint64_t)(ofx) | ((uint64_t)(ofy) << 32))
#define SCE_GS_SET_XYOFFSET_1	SCE_GS_SET_XYOFFSET
#define SCE_GS_SET_XYOFFSET_2	SCE_GS_SET_XYOFFSET

#define SCE_GS_SET_XYZ(x, y, z)						\
	((uint64_t)(x) | ((uint64_t)(y) << 16) | ((uint64_t)(z) << 32))
#define SCE_GS_SET_XYZ2		SCE_GS_SET_XYZ
#define SCE_GS_SET_XYZ3		SCE_GS_SET_XYZ

#define SCE_GS_SET_XYZF(x, y, z, f)					\
	((uint64_t)(x)        | ((uint64_t)(y) << 16) |			\
	((uint64_t)(z) << 32) | ((uint64_t)(f) << 56))
#define SCE_GS_SET_XYZF2	SCE_GS_SET_XYZF
#define SCE_GS_SET_XYZF3	SCE_GS_SET_XYZF

#define SCE_GS_SET_ZBUF(zbp, psm, zmsk)					\
	((uint64_t)(zbp) | ((uint64_t)(psm) << 24) | ((uint64_t)(zmsk) << 32))
#define SCE_GS_SET_ZBUF_1	SCE_GS_SET_ZBUF
#define SCE_GS_SET_ZBUF_2	SCE_GS_SET_ZBUF

/* ------------------------------------------------------------------ *
 *  GS privileged register value macros				      *
 * ------------------------------------------------------------------ */

#define SCE_GS_SET_PMODE(en1, en2, crtmd, mmod, amod, slbg, alp)	\
	((uint64_t)(en1)         | ((uint64_t)(en2) << 1) |		\
	((uint64_t)(crtmd) << 2) | ((uint64_t)(mmod) << 5) |		\
	((uint64_t)(amod) << 6)  | ((uint64_t)(slbg) << 7) |		\
	((uint64_t)(alp) << 8))

#define SCE_GS_SET_SMODE2(intr, ffmd, dpms)				\
	((uint64_t)(intr) | ((uint64_t)(ffmd) << 1) | ((uint64_t)(dpms) << 2))

#define SCE_GS_SET_DISPFB(fbp, fbw, psm, dbx, dby)			\
	((uint64_t)(fbp)        | ((uint64_t)(fbw) << 9)  |		\
	((uint64_t)(psm) << 15) | ((uint64_t)(dbx) << 32) |		\
	((uint64_t)(dby) << 43))
#define SCE_GS_SET_DISPFB1	SCE_GS_SET_DISPFB
#define SCE_GS_SET_DISPFB2	SCE_GS_SET_DISPFB

/*
 * DISPLAY takes dx/dy relative to the start of active video, so the CRTC
 * origin is folded in here: (0x27c, 25) for NTSC and (0x290, 36) for PAL,
 * with dy doubled in interlace because it counts half-lines.  Define
 * GS_PAL_MODE before including this header to build for PAL, exactly as with
 * the SDK.  These are the same four constants libgraph's sceGsSetDefDispEnv
 * carries in its own tables.
 */
#ifdef GS_PAL_MODE

#define SCE_GS_SET_DISPLAY_NOINTERLACE(dx, dy, magh, magv, dw, dh)	\
	((uint64_t)(0x290 + (dx))       | ((uint64_t)(36 + (dy)) << 12) | \
	((uint64_t)(magh) << 23)        | ((uint64_t)(magv) << 27) |	\
	((uint64_t)(dw) << 32)          | ((uint64_t)(dh) << 44))

#define SCE_GS_SET_DISPLAY_INTERLACE(dx, dy, magh, magv, dw, dh)	\
	((uint64_t)(0x290 + (dx))       | ((uint64_t)(72 + (dy)) << 12) | \
	((uint64_t)(magh) << 23)        | ((uint64_t)(magv) << 27) |	\
	((uint64_t)(dw) << 32)          | ((uint64_t)(dh) << 44))

#else

#define SCE_GS_SET_DISPLAY_NOINTERLACE(dx, dy, magh, magv, dw, dh)	\
	((uint64_t)(0x27c + (dx))       | ((uint64_t)(25 + (dy)) << 12) | \
	((uint64_t)(magh) << 23)        | ((uint64_t)(magv) << 27) |	\
	((uint64_t)(dw) << 32)          | ((uint64_t)(dh) << 44))

#define SCE_GS_SET_DISPLAY_INTERLACE(dx, dy, magh, magv, dw, dh)	\
	((uint64_t)(0x27c + (dx))       | ((uint64_t)(50 + (dy)) << 12) | \
	((uint64_t)(magh) << 23)        | ((uint64_t)(magv) << 27) |	\
	((uint64_t)(dw) << 32)          | ((uint64_t)(dh) << 44))

#endif /* GS_PAL_MODE */

#define SCE_GS_SET_DISPLAY	SCE_GS_SET_DISPLAY_INTERLACE
#define SCE_GS_SET_DISPLAY1	SCE_GS_SET_DISPLAY
#define SCE_GS_SET_DISPLAY2	SCE_GS_SET_DISPLAY

#define SCE_GS_SET_EXTBUF(exbp, exbw, fbin, wffmd, emoda, emodc, wdx, wdy) \
	((uint64_t)(exbp)         | ((uint64_t)(exbw) << 14)  |		\
	((uint64_t)(fbin) << 20)  | ((uint64_t)(wffmd) << 22) |		\
	((uint64_t)(emoda) << 23) | ((uint64_t)(emodc) << 25) |		\
	((uint64_t)(wdx) << 32)   | ((uint64_t)(wdy) << 43))

#define SCE_GS_SET_EXTDATA(sx, sy, smph, smpv, ww, wh)			\
	((uint64_t)(sx)          | ((uint64_t)(sy) << 12)   |		\
	((uint64_t)(smph) << 23) | ((uint64_t)(smpv) << 27) |		\
	((uint64_t)(ww) << 32)   | ((uint64_t)(wh) << 44))

#define SCE_GS_SET_EXTWRITE(write)	((uint64_t)(write))

#define SCE_GS_SET_BGCOLOR(r, g, b)					\
	((uint64_t)(r) | ((uint64_t)(g) << 8) | ((uint64_t)(b) << 16))

/* ------------------------------------------------------------------ *
 *  GS register fields                                                 *
 * ------------------------------------------------------------------ */

/*
 * Mask and offset for every field of the general-purpose GS registers, in
 * the same REG_FIELD_M / REG_FIELD_O spelling eeregs.h uses for the
 * hardware registers.  This is the third way of saying what the sceGs*
 * structs and the SCE_GS_SET_* macros above already say -- SDK-era source
 * uses all three, so all three are here.
 */

#define GS_PRIM_PRIM_M	(0x07 <<  0)
#define GS_PRIM_IIP_M 	(0x01 <<  3)
#define GS_PRIM_TME_M 	(0x01 <<  4)
#define GS_PRIM_FGE_M 	(0x01 <<  5)
#define GS_PRIM_ABE_M 	(0x01 <<  6)
#define GS_PRIM_AA1_M 	(0x01 <<  7)
#define GS_PRIM_FST_M 	(0x01 <<  8)
#define GS_PRIM_CTXT_M	(0x01 <<  9)
#define GS_PRIM_FIX_M 	(0x01 << 10)

#define GS_PRIM_PRIM_O	( 0)
#define GS_PRIM_IIP_O 	( 3)
#define GS_PRIM_TME_O 	( 4)
#define GS_PRIM_FGE_O 	( 5)
#define GS_PRIM_ABE_O 	( 6)
#define GS_PRIM_AA1_O 	( 7)
#define GS_PRIM_FST_O 	( 8)
#define GS_PRIM_CTXT_O	( 9)
#define GS_PRIM_FIX_O 	(10)

#define GS_XYOFFSET_OFX_M	(0xffff <<  0)
#define GS_XYOFFSET_OFY_M	((uint64_t)0xffff << 32)

#define GS_XYOFFSET_OFX_O	( 0)
#define GS_XYOFFSET_OFY_O	(32)

#define GS_TEX0_TBP0_M	(0x3fff <<  0)
#define GS_TEX0_TBW_M 	(0x3f << 14)
#define GS_TEX0_PSM_M 	(0x3f << 20)
#define GS_TEX0_TW_M  	(0x0f << 26)
#define GS_TEX0_TH_M  	((uint64_t)0x0f << 30)
#define GS_TEX0_TCC_M 	((uint64_t)0x01 << 34)
#define GS_TEX0_TFX_M 	((uint64_t)0x03 << 35)
#define GS_TEX0_CBP_M 	((uint64_t)0x3fff << 37)
#define GS_TEX0_CPSM_M	((uint64_t)0x0f << 51)
#define GS_TEX0_CSM_M 	((uint64_t)0x01 << 55)
#define GS_TEX0_CSA_M 	((uint64_t)0x1f << 56)
#define GS_TEX0_CLD_M 	((uint64_t)0x07 << 61)

#define GS_TEX0_TBP0_O	( 0)
#define GS_TEX0_TBW_O 	(14)
#define GS_TEX0_PSM_O 	(20)
#define GS_TEX0_TW_O  	(26)
#define GS_TEX0_TH_O  	(30)
#define GS_TEX0_TCC_O 	(34)
#define GS_TEX0_TFX_O 	(35)
#define GS_TEX0_CBP_O 	(37)
#define GS_TEX0_CPSM_O	(51)
#define GS_TEX0_CSM_O 	(55)
#define GS_TEX0_CSA_O 	(56)
#define GS_TEX0_CLD_O 	(61)

#define GS_TEX1_LCM_M 	(0x01 <<  0)
#define GS_TEX1_MXL_M 	(0x07 <<  2)
#define GS_TEX1_MMAG_M	(0x01 <<  5)
#define GS_TEX1_MMIN_M	(0x07 <<  6)
#define GS_TEX1_MTBA_M	(0x01 <<  9)
#define GS_TEX1_L_M   	(0x03 << 19)
#define GS_TEX1_K_M   	((uint64_t)0x0fff << 32)

#define GS_TEX1_LCM_O 	( 0)
#define GS_TEX1_MXL_O 	( 2)
#define GS_TEX1_MMAG_O	( 5)
#define GS_TEX1_MMIN_O	( 6)
#define GS_TEX1_MTBA_O	( 9)
#define GS_TEX1_L_O   	(19)
#define GS_TEX1_K_O   	(32)

#define GS_TEX2_PSM_M 	(0x3f << 20)
#define GS_TEX2_CBP_M 	((uint64_t)0x3fff << 37)
#define GS_TEX2_CPSM_M	((uint64_t)0x0f << 51)
#define GS_TEX2_CSM_M 	((uint64_t)0x01 << 55)
#define GS_TEX2_CSA_M 	((uint64_t)0x1f << 56)
#define GS_TEX2_CLD_M 	((uint64_t)0x07 << 61)

#define GS_TEX2_PSM_O 	(20)
#define GS_TEX2_CBP_O 	(37)
#define GS_TEX2_CPSM_O	(51)
#define GS_TEX2_CSM_O 	(55)
#define GS_TEX2_CSA_O 	(56)
#define GS_TEX2_CLD_O 	(61)

#define GS_TEXCLUT_CBW_M	(0x3f <<  0)
#define GS_TEXCLUT_COU_M	(0x3f <<  6)
#define GS_TEXCLUT_COV_M	(0x03ff << 12)

#define GS_TEXCLUT_CBW_O	( 0)
#define GS_TEXCLUT_COU_O	( 6)
#define GS_TEXCLUT_COV_O	(12)

#define GS_MIPTBP1_TBP1_M	(0x3fff <<  0)
#define GS_MIPTBP1_TBW1_M	(0x3f << 14)
#define GS_MIPTBP1_TBP2_M	((uint64_t)0x3fff << 20)
#define GS_MIPTBP1_TBW2_M	((uint64_t)0x3f << 34)
#define GS_MIPTBP1_TBP3_M	((uint64_t)0x3fff << 40)
#define GS_MIPTBP1_TBW3_M	((uint64_t)0x3f << 54)

#define GS_MIPTBP1_TBP1_O	( 0)
#define GS_MIPTBP1_TBW1_O	(14)
#define GS_MIPTBP1_TBP2_O	(20)
#define GS_MIPTBP1_TBW2_O	(34)
#define GS_MIPTBP1_TBP3_O	(40)
#define GS_MIPTBP1_TBW3_O	(54)

#define GS_MIPTBP2_TBP4_M	(0x3fff <<  0)
#define GS_MIPTBP2_TBW4_M	(0x3f << 14)
#define GS_MIPTBP2_TBP5_M	((uint64_t)0x3fff << 20)
#define GS_MIPTBP2_TBW5_M	((uint64_t)0x3f << 34)
#define GS_MIPTBP2_TBP6_M	((uint64_t)0x3fff << 40)
#define GS_MIPTBP2_TBW6_M	((uint64_t)0x3f << 54)

#define GS_MIPTBP2_TBP4_O	( 0)
#define GS_MIPTBP2_TBW4_O	(14)
#define GS_MIPTBP2_TBP5_O	(20)
#define GS_MIPTBP2_TBW5_O	(34)
#define GS_MIPTBP2_TBP6_O	(40)
#define GS_MIPTBP2_TBW6_O	(54)

#define GS_TEXA_TA0_M	(0xff <<  0)
#define GS_TEXA_AEM_M	(0x01 << 15)
#define GS_TEXA_TA1_M	((uint64_t)0xff << 32)

#define GS_TEXA_TA0_O	( 0)
#define GS_TEXA_AEM_O	(15)
#define GS_TEXA_TA1_O	(32)

#define GS_CLAMP_WMS_M 	(0x03 <<  0)
#define GS_CLAMP_WMT_M 	(0x03 <<  2)
#define GS_CLAMP_MINU_M	(0x03ff <<  4)
#define GS_CLAMP_MAXU_M	(0x03ff << 14)
#define GS_CLAMP_MINV_M	((uint64_t)0x03ff << 24)
#define GS_CLAMP_MAXV_M	((uint64_t)0x03ff << 34)

#define GS_CLAMP_WMS_O 	( 0)
#define GS_CLAMP_WMT_O 	( 2)
#define GS_CLAMP_MINU_O	( 4)
#define GS_CLAMP_MAXU_O	(14)
#define GS_CLAMP_MINV_O	(24)
#define GS_CLAMP_MAXV_O	(34)

#define GS_FOG_F_M	((uint64_t)0xff << 56)

#define GS_FOG_F_O	(56)

#define GS_FOGCOL_FCR_M	(0xff <<  0)
#define GS_FOGCOL_FCG_M	(0xff <<  8)
#define GS_FOGCOL_FCB_M	(0xff << 16)

#define GS_FOGCOL_FCR_O	( 0)
#define GS_FOGCOL_FCG_O	( 8)
#define GS_FOGCOL_FCB_O	(16)

#define GS_SCISSOR_SCAX0_M	(0x07ff <<  0)
#define GS_SCISSOR_SCAX1_M	(0x07ff << 16)
#define GS_SCISSOR_SCAY0_M	((uint64_t)0x07ff << 32)
#define GS_SCISSOR_SCAY1_M	((uint64_t)0x07ff << 48)

#define GS_SCISSOR_SCAX0_O	( 0)
#define GS_SCISSOR_SCAX1_O	(16)
#define GS_SCISSOR_SCAY0_O	(32)
#define GS_SCISSOR_SCAY1_O	(48)

#define GS_TEST_ATE_M  	(0x01 <<  0)
#define GS_TEST_ATST_M 	(0x07 <<  1)
#define GS_TEST_AREF_M 	(0xff <<  4)
#define GS_TEST_AFAIL_M	(0x03 << 12)
#define GS_TEST_DATE_M 	(0x01 << 14)
#define GS_TEST_DATM_M 	(0x01 << 15)
#define GS_TEST_ZTE_M  	(0x01 << 16)
#define GS_TEST_ZTST_M 	(0x03 << 17)

#define GS_TEST_ATE_O  	( 0)
#define GS_TEST_ATST_O 	( 1)
#define GS_TEST_AREF_O 	( 4)
#define GS_TEST_AFAIL_O	(12)
#define GS_TEST_DATE_O 	(14)
#define GS_TEST_DATM_O 	(15)
#define GS_TEST_ZTE_O  	(16)
#define GS_TEST_ZTST_O 	(17)

#define GS_ALPHA_A_M  	(0x03 <<  0)
#define GS_ALPHA_B_M  	(0x03 <<  2)
#define GS_ALPHA_C_M  	(0x03 <<  4)
#define GS_ALPHA_D_M  	(0x03 <<  6)
#define GS_ALPHA_FIX_M	((uint64_t)0xff << 32)

#define GS_ALPHA_A_O  	( 0)
#define GS_ALPHA_B_O  	( 2)
#define GS_ALPHA_C_O  	( 4)
#define GS_ALPHA_D_O  	( 6)
#define GS_ALPHA_FIX_O	(32)

#define GS_FRAME_FBP_M  	(0x01ff <<  0)
#define GS_FRAME_FBW_M  	(0x3f << 16)
#define GS_FRAME_PSM_M  	(0x3f << 24)
#define GS_FRAME_FBMSK_M	((uint64_t)0xffffffff << 32)

#define GS_FRAME_FBP_O  	( 0)
#define GS_FRAME_FBW_O  	(16)
#define GS_FRAME_PSM_O  	(24)
#define GS_FRAME_FBMSK_O	(32)

#define GS_ZBUF_ZBP_M 	(0x01ff <<  0)
#define GS_ZBUF_PSM_M 	(0x0f << 24)
#define GS_ZBUF_ZMSK_M	((uint64_t)0x01 << 32)

#define GS_ZBUF_ZBP_O 	( 0)
#define GS_ZBUF_PSM_O 	(24)
#define GS_ZBUF_ZMSK_O	(32)

#define GS_BITBLTBUF_SBP_M 	(0x3fff <<  0)
#define GS_BITBLTBUF_SBW_M 	(0x3f << 16)
#define GS_BITBLTBUF_SPSM_M	(0x3f << 24)
#define GS_BITBLTBUF_DBP_M 	((uint64_t)0x3fff << 32)
#define GS_BITBLTBUF_DBW_M 	((uint64_t)0x3f << 48)
#define GS_BITBLTBUF_DPSM_M	((uint64_t)0x3f << 56)

#define GS_BITBLTBUF_SBP_O 	( 0)
#define GS_BITBLTBUF_SBW_O 	(16)
#define GS_BITBLTBUF_SPSM_O	(24)
#define GS_BITBLTBUF_DBP_O 	(32)
#define GS_BITBLTBUF_DBW_O 	(48)
#define GS_BITBLTBUF_DPSM_O	(56)

#define GS_TRXPOS_SSAX_M	(0x07ff <<  0)
#define GS_TRXPOS_SSAY_M	(0x07ff << 16)
#define GS_TRXPOS_DSAX_M	((uint64_t)0x07ff << 32)
#define GS_TRXPOS_DSAY_M	((uint64_t)0x07ff << 48)
#define GS_TRXPOS_DIR_M 	((uint64_t)0x03 << 59)

#define GS_TRXPOS_SSAX_O	( 0)
#define GS_TRXPOS_SSAY_O	(16)
#define GS_TRXPOS_DSAX_O	(32)
#define GS_TRXPOS_DSAY_O	(48)
#define GS_TRXPOS_DIR_O 	(59)

#define GS_TRXREG_RRW_M	(0x0fff <<  0)
#define GS_TRXREG_RRH_M	((uint64_t)0x0fff << 32)

#define GS_TRXREG_RRW_O	( 0)
#define GS_TRXREG_RRH_O	(32)

/* ------------------------------------------------------------------ *
 *  GS registers as bitfield structs				      *
 * ------------------------------------------------------------------ */

/*
 * One struct per register, each exactly 64 bits.  These need 64-bit
 * bitfields, not the 32-bit ones eeregs.h uses for the privileged
 * registers, because several fields straddle bit 32 -- TEX0's TH is bits
 * 30..33.  The pad members are named after the bit they start at.
 */

typedef struct {
	uint64_t A     :  2;
	uint64_t B     :  2;
	uint64_t C     :  2;
	uint64_t D     :  2;
	uint64_t pad8  : 24;
	uint64_t FIX   :  8;
	uint64_t pad40 : 24;
} sceGsAlpha;

typedef struct {
	uint64_t SBP   : 14;
	uint64_t pad14 :  2;
	uint64_t SBW   :  6;
	uint64_t pad22 :  2;
	uint64_t SPSM  :  6;
	uint64_t pad30 :  2;
	uint64_t DBP   : 14;
	uint64_t pad46 :  2;
	uint64_t DBW   :  6;
	uint64_t pad54 :  2;
	uint64_t DPSM  :  6;
	uint64_t pad62 :  2;
} sceGsBitbltbuf;

typedef struct {
	uint64_t WMS   :  2;
	uint64_t WMT   :  2;
	uint64_t MINU  : 10;
	uint64_t MAXU  : 10;
	uint64_t MINV  : 10;
	uint64_t MAXV  : 10;
	uint64_t pad44 : 20;
} sceGsClamp;

typedef struct {
	uint64_t CLAMP :  1;
	uint64_t pad01 : 63;
} sceGsColclamp;

typedef struct {
	uint64_t DIMX00 : 3;
	uint64_t pad00   : 1;
	uint64_t DIMX01 : 3;
	uint64_t pad01   : 1;
	uint64_t DIMX02 : 3;
	uint64_t pad02   : 1;
	uint64_t DIMX03 : 3;
	uint64_t pad03   : 1;
	uint64_t DIMX10 : 3;
	uint64_t pad10   : 1;
	uint64_t DIMX11 : 3;
	uint64_t pad11   : 1;
	uint64_t DIMX12 : 3;
	uint64_t pad12   : 1;
	uint64_t DIMX13 : 3;
	uint64_t pad13   : 1;
	uint64_t DIMX20 : 3;
	uint64_t pad20   : 1;
	uint64_t DIMX21 : 3;
	uint64_t pad21   : 1;
	uint64_t DIMX22 : 3;
	uint64_t pad22   : 1;
	uint64_t DIMX23 : 3;
	uint64_t pad23   : 1;
	uint64_t DIMX30 : 3;
	uint64_t pad30   : 1;
	uint64_t DIMX31 : 3;
	uint64_t pad31   : 1;
	uint64_t DIMX32 : 3;
	uint64_t pad32   : 1;
	uint64_t DIMX33 : 3;
	uint64_t pad33   : 1;
} sceGsDimx;

typedef struct {
	uint64_t DTHE  :  1;
	uint64_t pad01 : 63;
} sceGsDthe;

typedef struct {
	uint64_t FBA   :  1;
	uint64_t pad01 : 63;
} sceGsFba;

typedef struct {
	uint64_t pad00;
} sceGsFinish;

typedef struct {
	uint64_t pad00 : 56;
	uint64_t F     :  8;
} sceGsFog;

typedef struct {
	uint64_t FCR   :  8;
	uint64_t FCG   :  8;
	uint64_t FCB   :  8;
	uint64_t pad24 : 40;
} sceGsFogcol;

typedef struct {
	uint64_t FBP   :  9;
	uint64_t pad09 :  7;
	uint64_t FBW   :  6;
	uint64_t pad22 :  2;
	uint64_t PSM   :  6;
	uint64_t pad30 :  2;
	uint64_t FBMSK : 32;
} sceGsFrame;

typedef struct {
	uint64_t WDATA;
} sceGsHwreg;

typedef struct {
	uint32_t ID;
	uint32_t IDMSK;
} sceGsLabel;

typedef struct {
	uint64_t TBP1  : 14;
	uint64_t TBW1  :  6;
	uint64_t TBP2  : 14;
	uint64_t TBW2  :  6;
	uint64_t TBP3  : 14;
	uint64_t TBW3  :  6;
	uint64_t pad60 :  4;
} sceGsMiptbp1;

typedef struct {
	uint64_t TBP4  : 14;
	uint64_t TBW4  :  6;
	uint64_t TBP5  : 14;
	uint64_t TBW5  :  6;
	uint64_t TBP6  : 14;
	uint64_t TBW6  :  6;
	uint64_t pad60 :  4;
} sceGsMiptbp2;

typedef struct {
	uint64_t PABE  :  1;
	uint64_t pad01 : 63;
} sceGsPabe;

typedef struct {
	uint64_t PRIM  :  3;
	uint64_t IIP   :  1;
	uint64_t TME   :  1;
	uint64_t FGE   :  1;
	uint64_t ABE   :  1;
	uint64_t AA1   :  1;
	uint64_t FST   :  1;
	uint64_t CTXT  :  1;
	uint64_t FIX   :  1;
	uint64_t pad11 : 53;
} sceGsPrim;

typedef struct {
	uint64_t pad00 :  3;
	uint64_t IIP   :  1;
	uint64_t TME   :  1;
	uint64_t FGE   :  1;
	uint64_t ABE   :  1;
	uint64_t AA1   :  1;
	uint64_t FST   :  1;
	uint64_t CTXT  :  1;
	uint64_t FIX   :  1;
	uint64_t pad11 : 53;
} sceGsPrmode;

typedef struct {
	uint64_t AC    :  1;
	uint64_t pad01 : 63;
} sceGsPrmodecont;

/* Q really is a float sharing the quadword, not a bitfield */
typedef struct {
	uint32_t R : 8;
	uint32_t G : 8;
	uint32_t B : 8;
	uint32_t A : 8;
	float    Q;
} sceGsRgbaq;

typedef struct {
	uint64_t MSK   :  2;
	uint64_t pad02 : 62;
} sceGsScanmsk;

typedef struct {
	uint64_t SCAX0 : 11;
	uint64_t pad11 :  5;
	uint64_t SCAX1 : 11;
	uint64_t pad27 :  5;
	uint64_t SCAY0 : 11;
	uint64_t pad43 :  5;
	uint64_t SCAY1 : 11;
	uint64_t pad59 :  5;
} sceGsScissor;

typedef struct {
	uint32_t ID;
	uint32_t IDMSK;
} sceGsSignal;

typedef struct {
	float S;
	float T;
} sceGsSt;

typedef struct {
	uint64_t ATE   :  1;
	uint64_t ATST  :  3;
	uint64_t AREF  :  8;
	uint64_t AFAIL :  2;
	uint64_t DATE  :  1;
	uint64_t DATM  :  1;
	uint64_t ZTE   :  1;
	uint64_t ZTST  :  2;
	uint64_t pad19 : 45;
} sceGsTest;

typedef struct {
	uint64_t TBP0 : 14;
	uint64_t TBW  :  6;
	uint64_t PSM  :  6;
	uint64_t TW   :  4;
	uint64_t TH   :  4;
	uint64_t TCC  :  1;
	uint64_t TFX  :  2;
	uint64_t CBP  : 14;
	uint64_t CPSM :  4;
	uint64_t CSM  :  1;
	uint64_t CSA  :  5;
	uint64_t CLD  :  3;
} sceGsTex0;

typedef struct {
	uint64_t LCM   :  1;
	uint64_t pad01 :  1;
	uint64_t MXL   :  3;
	uint64_t MMAG  :  1;
	uint64_t MMIN  :  3;
	uint64_t MTBA  :  1;
	uint64_t pad10 :  9;
	uint64_t L     :  2;
	uint64_t pad21 : 11;
	uint64_t K     : 12;
	uint64_t pad44 : 20;
} sceGsTex1;

typedef struct {
	uint64_t pad00 : 20;
	uint64_t PSM   :  6;
	uint64_t pad26 : 11;
	uint64_t CBP   : 14;
	uint64_t CPSM  :  4;
	uint64_t CSM   :  1;
	uint64_t CSA   :  5;
	uint64_t CLD   :  3;
} sceGsTex2;

typedef struct {
	uint64_t TA0   :  8;
	uint64_t pad08 :  7;
	uint64_t AEM   :  1;
	uint64_t pad16 : 16;
	uint64_t TA1   :  8;
	uint64_t pad40 : 24;
} sceGsTexa;

typedef struct {
	uint64_t CBW   :  6;
	uint64_t COU   :  6;
	uint64_t COV   : 10;
	uint64_t pad22 : 42;
} sceGsTexclut;

typedef struct {
	uint64_t pad00;
} sceGsTexflush;

typedef struct {
	uint64_t XDR   :  2;
	uint64_t pad02 : 62;
} sceGsTrxdir;

typedef struct {
	uint64_t SSAX  : 11;
	uint64_t pad11 :  5;
	uint64_t SSAY  : 11;
	uint64_t pad27 :  5;
	uint64_t DSAX  : 11;
	uint64_t pad43 :  5;
	uint64_t DSAY  : 11;
	uint64_t DIR   :  2;
	uint64_t pad61 :  3;
} sceGsTrxpos;

typedef struct {
	uint64_t RRW   : 12;
	uint64_t pad12 : 20;
	uint64_t RRH   : 12;
	uint64_t pad44 : 20;
} sceGsTrxreg;

typedef struct {
	uint64_t U     : 14;
	uint64_t pad14 :  2;
	uint64_t V     : 14;
	uint64_t pad30 : 34;
} sceGsUv;

typedef struct {
	uint64_t OFX   : 16;
	uint64_t pad16 : 16;
	uint64_t OFY   : 16;
	uint64_t pad48 : 16;
} sceGsXyoffset;

typedef struct {
	uint64_t X : 16;
	uint64_t Y : 16;
	uint64_t Z : 32;
} sceGsXyz;

typedef struct {
	uint64_t X : 16;
	uint64_t Y : 16;
	uint64_t Z : 24;
	uint64_t F :  8;
} sceGsXyzf;

typedef struct {
	uint64_t ZBP   :  9;
	uint64_t pad09 : 15;
	uint64_t PSM   :  4;
	uint64_t pad28 :  4;
	uint64_t ZMSK  :  1;
	uint64_t pad33 : 31;
} sceGsZbuf;

#endif /* _EESTRUCT_H_ */
