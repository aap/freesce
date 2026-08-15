/*
 * libgraph - graph012.o
 *
 * Reverse engineered from scelibs/graph012.o.
 */

#include "libgraph_i.h"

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
