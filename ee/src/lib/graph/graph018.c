/*
 * libgraph - graph018.o
 *
 * Reverse engineered from scelibs/graph018.o.
 */

#include "libgraph_i.h"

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
