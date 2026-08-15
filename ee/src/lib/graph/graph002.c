/*
 * libgraph - graph002.o
 *
 * Reverse engineered from scelibs/graph002.o.
 */

#include "libgraph_i.h"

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
