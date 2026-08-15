/*
 * libgraph - graph017.o
 *
 * Reverse engineered from scelibs/graph017.o.
 */

#include "libgraph_i.h"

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
