/*
 * libgraph - graph015.o
 *
 * Reverse engineered from scelibs/graph015.o.
 */

#include "libgraph_i.h"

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
