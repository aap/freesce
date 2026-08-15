/*
 * libgraph internals, shared by the graph0NN.c files.
 *
 * The original library is one function per object, so each graph0NN.c is a
 * translation unit of its own and this header carries everything they have in
 * common.  Nothing here is part of the public API.
 */

#ifndef _LIBGRAPH_I_H_
#define _LIBGRAPH_I_H_

#include <eekernel.h>

#include "libgraph.h"

/*
 * Kernel entries used across the library.  These live in libkernl.a but are
 * not declared in any of the shipped ee*.h headers.  VSync2() really does
 * return 64 bits (a GS_CSR snapshot) -- sceGsSyncV() shifts it with dsra.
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
 * Physical address for a DMA MADR, with the scratchpad fixup.  Same test the
 * original inlines at each site: bits 28..30 all set means scratchpad, and
 * bit 31 is deliberately not looked at.
 */
#define GSMADR(p)							\
	((((uint32_t)(p) & 0x70000000) == 0x70000000)			\
	    ? ((((uint32_t)(p) & 0x0fffffff)) | 0x80000000)			\
	    : ((uint32_t)(p) & 0x0fffffff))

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

/* a GS register address that does not exist, so a write to it does nothing */
#define GS_NOREG	0x7f

#endif
