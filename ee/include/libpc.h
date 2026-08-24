#ifndef _LIBPC_H_
#define _LIBPC_H_

/*
 * R5900 performance counters.
 *
 * PCCR, the control register, holds two independent counter configurations
 * plus a global enable:
 *
 *   31                 19        15 14 13 12 11    9         5  4  3  2  1  0
 *  +---+--------------+-----------+--+--+--+--+---+-----------+--+--+--+--+--+
 *  |CTE|              |  EVENT1   |U1|S1|K1|E1|   |  EVENT0   |U0|S0|K0|E0|  |
 *  +---+--------------+-----------+--+--+--+--+---+-----------+--+--+--+--+--+
 *
 * Un/Sn/Kn/En select which privilege levels counter n counts in (user,
 * supervisor, kernel, exception level).  EVENTn picks what is counted; the
 * two counters have different event tables.
 */

#define SCE_PC_EXL0    (1  <<  1)
#define SCE_PC_K0      (1  <<  2)
#define SCE_PC_S0      (1  <<  3)
#define SCE_PC_U0      (1  <<  4)
#define SCE_PC_EVENT0  (31 <<  5)
#define SCE_PC_EXL1    (1  << 11)
#define SCE_PC_K1      (1  << 12)
#define SCE_PC_S1      (1  << 13)
#define SCE_PC_U1      (1  << 14)
#define SCE_PC_EVENT1  (31 << 15)
#define SCE_PC_CTE     (1  << 31)

/* counter 0 events */
#define SCE_PC0_RESERVED            ( 0 <<  5)
#define SCE_PC0_CPU_CYCLE           ( 1 <<  5)	/* processor cycle */
#define SCE_PC0_SINGLE_ISSUE        ( 2 <<  5)	/* single instruction issue */
#define SCE_PC0_BRANCH_ISSUED       ( 3 <<  5)	/* branch issued */
#define SCE_PC0_BTAC_MISS           ( 4 <<  5)	/* BTAC miss */
#define SCE_PC0_ITLB_MISS           ( 5 <<  5)	/* ITLB miss */
#define SCE_PC0_ICACHE_MISS         ( 6 <<  5)	/* instruction cache miss */
#define SCE_PC0_DTLB_ACCESSED       ( 7 <<  5)	/* DTLB accessed */
#define SCE_PC0_NONBLOCK_LOAD       ( 8 <<  5)	/* non-blocking load */
#define SCE_PC0_WBB_SINGLE_REQ      ( 9 <<  5)	/* WBB single request */
#define SCE_PC0_WBB_BURST_REQ       (10 <<  5)	/* WBB burst request */
#define SCE_PC0_ADDR_BUS_BUSY       (11 <<  5)	/* CPU address bus busy */
#define SCE_PC0_INST_COMP           (12 <<  5)	/* instruction completed */
#define SCE_PC0_NON_BDS_COMP        (13 <<  5)	/* non-BDS instr completed */
#define SCE_PC0_COP2_COMP           (14 <<  5)	/* COP2 instr completed */
#define SCE_PC0_LOAD_COMP           (15 <<  5)	/* load completed */
#define SCE_PC0_NO_EVENT            (16 <<  5)	/* no event */

/* counter 1 events */
#define SCE_PC1_LOW_BRANCH_ISSUED   ( 0 << 15)	/* low-order branch issued */
#define SCE_PC1_CPU_CYCLE           ( 1 << 15)	/* processor cycle */
#define SCE_PC1_DUAL_ISSUE          ( 2 << 15)	/* dual instruction issue */
#define SCE_PC1_BRANCH_MISS_PREDICT ( 3 << 15)	/* branch mispredicted */
#define SCE_PC1_TLB_MISS            ( 4 << 15)	/* TLB miss */
#define SCE_PC1_DTLB_MISS           ( 5 << 15)	/* DTLB miss */
#define SCE_PC1_DCACHE_MISS         ( 6 << 15)	/* data cache miss */
#define SCE_PC1_WBB_SINGLE_UNAVAIL  ( 7 << 15)	/* WBB single req unavailable */
#define SCE_PC1_WBB_BURST_UNAVAIL   ( 8 << 15)	/* WBB burst req unavailable */
#define SCE_PC1_WBB_BURST_ALMOST    ( 9 << 15)	/* WBB burst req almost full */
#define SCE_PC1_WBB_BURST_FULL      (10 << 15)	/* WBB burst req full */
#define SCE_PC1_DATA_BUS_BUSY       (11 << 15)	/* CPU data bus busy */
#define SCE_PC1_INST_COMP           (12 << 15)	/* instruction completed */
#define SCE_PC1_NON_BDS_COMP        (13 << 15)	/* non-BDS instr completed */
#define SCE_PC1_COP1_COMP           (14 << 15)	/* COP1 instr completed */
#define SCE_PC1_STORE_COMP          (15 << 15)	/* store completed */
#define SCE_PC1_NO_EVENT            (16 << 15)	/* no event */

#if !defined(_LANGUAGE_ASSEMBLY)

#ifdef __cplusplus
extern "C" {
#endif

void scePcStart(int control, int counter0, int counter1);
void scePcStop(void);
/* scePcGetErxEntries and the ERX module table don't exist yet at 2.4 -- see
 * libpc.a's own member list (one flat libpc.o, no entry/erxexport members). */

#ifdef __cplusplus
}
#endif

/*
 * The counters are readable from user mode, so these are inline.  As
 * "extern __inline__" gcc emits no out-of-line copy; libpc_defence.c provides
 * one for translation units that end up not inlining them.
 */
#ifndef INLINE
#if defined(__GNUC__) && __GNUC__ >= 4
#define INLINE  extern __inline__ __attribute__((gnu_inline))
#else
#define INLINE  extern __inline__
#endif
#endif

INLINE int scePcGetCounter0(void);
INLINE int scePcGetCounter0(void)
{
	register int ctr0;
	__asm__ __volatile__ ("mfpc %0, 0" : "=r" (ctr0));
	return ctr0;
}

INLINE int scePcGetCounter1(void);
INLINE int scePcGetCounter1(void)
{
	register int ctr1;
	__asm__ __volatile__ ("mfpc %0, 1" : "=r" (ctr1));
	return ctr1;
}

#undef INLINE

#endif /* !_LANGUAGE_ASSEMBLY */

#endif
