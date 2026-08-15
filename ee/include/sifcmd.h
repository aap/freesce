/*
 * sifcmd.h -- the SIF command layer: short packets with a handler table.
 *
 * freesce replacement for the SDK header of the same name.  No deliberate
 * differences: the packet header is a bitfield struct that the IOP side
 * reads word for word, so the field order and widths below are the SDK's.
 *
 * The layer underneath is <sif.h>; sceSifSendCmd() is what <sifrpc.h>'s
 * RPC client is built on.
 */

#ifndef _SIFCMD_H_DEFS
#define _SIFCMD_H_DEFS

#if defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus)
extern "C" {
#endif

/* set in a function code to mean "system handler table", not the user's */
#define SIF_CMDI_SYSTEM 0x80000000

/* command packet header, 128 bits */
typedef struct {
    unsigned int    psize:8;    /* packet size: 16 (header only) .. 16*7  */
    unsigned int    dsize:24;   /* size of the attached data              */
    unsigned int    daddr;      /* address of the attached data           */
    unsigned int    fcode;      /* function code to dispatch on           */
    unsigned int    opt;        /* passed through; system does not use it */
} sceSifCmdHdr;

typedef void (* sceSifCmdHandler)(void *, void *);

typedef struct {
    sceSifCmdHandler    func;
    void                *data;
    void                *gp;
} sceSifCmdData;

/* the system function codes, handled by the system table */
#define SIF_CMDC_CHANGE_SADDR   ( SIF_CMDI_SYSTEM | 0x00000000)
#define SIF_CMDC_SET_SREG       ( SIF_CMDI_SYSTEM | 0x00000001)
#define SIF_CMDC_INIT_CMD       ( SIF_CMDI_SYSTEM | 0x00000002)
#define SIF_CMDC_RESET_CMD      ( SIF_CMDI_SYSTEM | 0x00000003)

/* SIF_CMDC_CHANGE_SADDR: "receive packets at this address from now on" */
typedef struct {
    sceSifCmdHdr    chdr;
    void            *newaddr;
} sceSifCmdCSData;                      /* system use                     */

/* SIF_CMDC_SET_SREG: software registers 0..31, of which 0..7 are the
 * system's */
typedef struct {
    sceSifCmdHdr    chdr;
    int             rno;
    unsigned int    value;
} sceSifCmdSRData;

/* SIF_CMDC_RESET_CMD: reset the IOP modules */
typedef struct {
    sceSifCmdHdr    chdr;
    int             size;
    int             flag;
    char            arg[80];
} sceSifCmdResetData;                   /* system use                     */

void sceSifInitCmd(void);
void sceSifExitCmd(void);

unsigned int sceSifGetSreg(int);
unsigned int sceSifSetSreg(int,unsigned int);

sceSifCmdData * sceSifSetCmdBuffer(sceSifCmdData *, int);
sceSifCmdData * sceSifSetSysCmdBuffer(sceSifCmdData *, int); /* system use */

void sceSifAddCmdHandler(unsigned int,sceSifCmdHandler,void *);
void sceSifRemoveCmdHandler(unsigned int);

unsigned int sceSifSendCmd(unsigned int,void *,int,void *, void *, int);
unsigned int isceSifSendCmd(unsigned int,void *,int,void *, void *, int);

void sceSifWriteBackDCache(const void *, int);          /* EE only        */

/* sceSifSendCmd() mode bits */
#define SIF_CMDM_INTR   0x01    /* caller is not in an interrupt area     */
#define SIF_CMDM_TAG    0x02
#define SIF_CMDM_WBDC   0x04    /* write back the attached data first     */

#if defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus)
}
#endif

#endif /* _SIFCMD_H_DEFS */
