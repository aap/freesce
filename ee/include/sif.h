/*
 * sif.h -- the raw Sub-system InterFace: DMA between EE and IOP.
 *
 * freesce replacement for the SDK header of the same name.  No deliberate
 * differences.  Nothing here names `long' (see include/stdint.h for why),
 * and sceSifDmaData is laid out field-for-field as the SDK has it because
 * the kernel reads the descriptor directly.
 *
 * The transfer entries themselves are kernel syscalls and live in libkernl;
 * this header only declares them.  The command and RPC layers built on top
 * are in <sifcmd.h> and <sifrpc.h>.
 */

#ifndef _SIF_H_DEFS
#define _SIF_H_DEFS

#if defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus)
extern "C" {
#endif

/* bits in the SIF init flag word */
#define SIF_INIT        (1 << 0)
#define SIF_INIT2       (1 << 1)
#define SIF_CMD_FLG     (1 << 17)

#define SIF_DBG_1       (1 << 2)
#define SIF_DBG_2       (1 << 3)
#define SIF_DBG_3       (1 << 4)

/* sceSifDmaData.mode: direction.  Three spellings of the same two bits,
 * because the same header serves both sides of the interface. */
#define SIF_FROM_IO     0x0
#define SIF_TO_IO       0x1
#define SIF_FROM_IOP    0x0
#define SIF_TO_IOP      0x1
#define SIF_FROM_EE     0x0
#define SIF_TO_EE       0x1

/* sceSifDmaData.mode: transfer options */
#define SIF_DMA_INT     0x2         /* interrupt the receiver             */
#define SIF_DMA_INT_I   0x2         /* ... on the incoming side           */
#define SIF_DMA_INT_O   0x4         /* ... on the outgoing side           */

#define SIF_DMA_SPR     0x8         /* source is the scratchpad           */

#define SIF_DMA_BSN     0x10
#define SIF_DMA_TAG     0x20        /* `data' points at a DMA tag chain   */

#define SIF_DMA_ERT     0x40

/* SIF hardware register selectors for sceSifGetReg()/sceSifSetReg().
 * Confirmed against sceSifInitCmd()'s handshake: reg 4 is polled and
 * masked against 0x20000 (SIF_STAT_CMDINIT below), reg 3 is written
 * 0x20000 both to announce readiness and later to ack/clear the IOP's
 * flag -- exactly the MAINADDR/SUBADDR/MSFLAG/SMFLAG roles ps2sdk's
 * (independently written) IOP-side sifman.h uses the same numbering
 * for.  Also see SIF_SYSREG_{SUBADDR,MAINADDR} below: the same four
 * registers have software-mirrored "system" copies at reg|0x80000000,
 * one lower than their raw-register number, used to skip the handshake
 * on a second sceSifInitCmd() call. */
#define SIF_MAINADDR    0x1         /* EE receive-buffer address          */
#define SIF_SUBADDR     0x2         /* IOP receive-buffer address         */
#define SIF_MSFLG       0x3         /* main -> sub  flag word             */
#define SIF_SMFLG       0x4         /* sub  -> main flag word             */

/* software-mirrored copies of the above, read back without touching the
 * real SIF hardware; sceSifInitCmd() publishes SUBADDR/MAINADDR here so
 * a second call (or another library) can find them without re-running
 * the IOP handshake. */
#define SIF_SYSREG_SUBADDR  0x80000000
#define SIF_SYSREG_MAINADDR 0x80000001
/* 2.0-only: sceSifInitRpc's own readiness latch, same idea as SUBADDR/
 * MAINADDR above but for the RPC layer -- lets a second sceSifInitRpc()
 * (after sceSifExitRpc(), without the IOP having reset) skip re-sending
 * the SIF_CMDC_INIT_CMD announce and re-waiting on softreg[0]. */
#define SIF_SYSREG_RPCINIT  0x80000002

#define SIF_STAT_CMDINIT    0x20000 /* SIF_SMFLG bit: IOP SIFCMD is up    */

/* for the ELF loader */
extern void sceSifAcceptData(void);     /* EE only, system use            */

extern void sceSifInit(void);           /* system use                     */

extern void sceSifSetDChain(void);
extern void isceSifSetDChain(void);

typedef struct {
    unsigned int    data;       /* source address, this side             */
    unsigned int    addr;       /* destination address, the other side   */
    unsigned int    size;       /* bytes                                 */
    unsigned int    mode;       /* SIF_TO_IOP | SIF_DMA_*                 */
} sceSifDmaData;

extern unsigned int sceSifSetDma(sceSifDmaData *sdd, int len);
extern unsigned int isceSifSetDma(sceSifDmaData *sdd, int len);
extern int sceSifDmaStat(unsigned int id);
extern int isceSifDmaStat(unsigned int id);
extern int sceSifStopDma(int id);

/* Not declared by the SDK's sif.h, but exported by its libkernl and called
 * by its own sifcmd/sifrpc: the accessors for the four SIF hardware
 * registers above.  Kernel syscalls 122 and 121.  Declared here because
 * freesce's sifcmd.c needs them and there is nowhere better; system use. */
extern unsigned int sceSifGetReg(unsigned int reg);
extern unsigned int sceSifSetReg(unsigned int reg, unsigned int val);

#if defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus)
}
#endif

#endif /* _SIF_H_DEFS */
