/*
 * libcdvd internal interface, shared by cdvd000.c and the one-function
 * wrapper objects (cdvd0NN.c).
 *
 * Toolchain split as in cdvd000.c: both branches use freesce's own
 * sifrpc.h (include/ wins); its sceSifClientData has the server pointer
 * at offset 36, and this ps2sdk's client struct plus the sceSif* symbols
 * in its libkernel share that layout, so the SIF calls are the same.
 */

#ifndef _LIBCDVD_I_H
#define _LIBCDVD_I_H

#include <eekernel.h>
#include <libcdvd.h>
#include <string.h>

#ifdef __ee__
#include <sifcmd.h>	/* sceSifAddCmdHandler, sceSifRemoveCmdHandler */
#define CD_ADDHANDLER(id, f)	sceSifAddCmdHandler((id), (sceSifCmdHandler)(f), (void *)0)
#else
#define _EE 1			/* ps2sdk's tamtypes.h insists on it */
#include <tamtypes.h>	/* ps2sdk headers assume it */
#include <sifcmd.h>	/* sceSifAddCmdHandler, sceSifRemoveCmdHandler */
#include <stdio.h>	/* printf, which plays scePrintf below */
#define scePrintf printf	/* ps2sdk has no scePrintf symbol */
#define CD_ADDHANDLER(id, f)	sceSifAddCmdHandler((id), (void *)(f), 0)
#endif

#include <sifrpc.h>	/* sceSifClientData, sceSifBindRpc, sceSifCallRpc */

typedef sceSifClientData cd_sifclient;

#define CD_SERVER(cd)		((&(cd))->serve)
#define CD_CREATESEMA(p)	CreateSema((struct SemaParam *)(p))
#define CD_CHECKSTAT(cd)	sceSifCheckStatRpc((sceSifRpcData *)(cd))
#define CD_UNCACHED(p)	((volatile uint32_t *)(0x20000000 | (uintptr_t)(p)))

/* globals defined by cdvd000.c */
extern int SCE_CD_debug;

/* cdvd000.c's 2.4-era micro-sleep (the kernel has no DelayThread at
 * this vintage); used by cdvd047/048's poll loops too. */
int sceCdDelayThread(unsigned int usec);
extern int _sceCd_ncmd_semid;
extern int _sceCd_scmd_semid;
extern int _sceCd_rcmd_semid;
extern int _sceCd_c_cb_sem;
extern int _sceCd_ee_read_mode;
extern int _sceCd_old_module;
extern int _sceCd_CdInit_ON;
extern int sceCdCbfunc_num;
extern int sceCdCbfunc_number;
extern uint8_t _sceCd_ncmdrdata[0x80];
extern uint8_t _sceCd_ncmdsdata[0x1000];
extern uint8_t _sceCd_rd_intr_data[0x90];
extern uint32_t _sceCd_Read_cur_pos;
extern cd_sifclient _sceCd_cd_ncmd;
extern uint8_t _sceCd_scmdrdata[0x440];
extern uint8_t _sceCd_scmdsdata[0x440];
extern uint8_t _sceCd_rcmdrdata[0x100];
extern cd_sifclient _sceCd_cd_scmd;

/* internal entry points from cdvd000.c */
int _sceCd_ncmd_prechk(int);
int _sceCd_scmd_prechk(int);
int _sceCdSC(int, int *);
void _sceCd_cd_callback(void *);
void _sceCd_cd_read_intr(void *);
int sceCdNcmdDiskReady(void);
int sceCdDiskReady_old(int);

/* internal entry points from cdvd008.c */
int _sceCdSetTimeout(int, int);
int sceCdReadCDDA0(uint32_t, uint32_t, void *, sceCdRMode *, int);

/* the stream masters (cdvd047/cdvd048), called by their wrappers */
int sceCdStream(uint32_t, uint32_t, uint32_t, uint32_t, uint8_t *);
int sceCddaStream(uint32_t, uint32_t, uint32_t, uint32_t, uint8_t *);

/* callback numbers beyond the public header's SCECdFuncRead..Break: the
 * CDDA-stream completion is recorded as 12 (used by cdvd008/048).
 */
#define SCECdFuncCddaStream 12

#endif /* _LIBCDVD_I_H */
