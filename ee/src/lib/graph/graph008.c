/*
 * libgraph - graph008.o
 *
 * Reverse engineered from scelibs/graph008.o.
 */

#include "libgraph_i.h"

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
