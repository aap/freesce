/*
 * libgraph - graph016.o
 *
 * Reverse engineered from scelibs/graph016.o.
 */

#include "libgraph_i.h"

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
