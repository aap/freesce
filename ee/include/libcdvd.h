#ifndef _LIBCDVD_H
#define _LIBCDVD_H

/*
 * CDVD library (libcdvd), reimplemented from the SCE header of the same
 * name (Runtime Library 3.0, header v0.03 by kashiwabara).
 *
 * The 3.0.3 library exports three functions the header does not declare:
 * sceCddaStPause, sceCddaStResume and sceCdNcmdDiskReady.  They are
 * declared below and noted where added.
 */

#include <eetypes.h>

/*
 * CD-ROM Basic System
 */

/* Flag for sceOpen() CDVD local usage */
#define SCE_CdSTREAM      0x40000000  /* CD/DVD Media Stream open */
#define SCE_CdCACHE       0x10000000  /* CD/DVD Media Cache  open */

/*
 * Macros for READ Data pattern
 */
#define SCECdSecS2048           0       /* sector size 2048 */
#define SCECdSecS2328           1       /* sector size 2328 System Use */
#define SCECdSecS2340           2       /* sector size 2340 System Use */

/*
 * Macros for CDDA READ Data pattern
 */
#define SCECdSecS2352           0       /* sector size 2352  CD-DA read */

/*
 * Macros for Spindle control
 */
#define SCECdSpinMax            0
#define SCECdSpinNom            1
#define SCECdSpinStm            0
#define SCECdSpinDvdDL0         0
#define SCECdSpinX1             2

/*
 * Macros for Error code
 */
#define SCECdErFAIL             -1      /* sceCdGetError() function itself failed */
#define SCECdErNO               0x00    /* No Error */
#define SCECdErEOM              0x32
#define SCECdErTRMOPN           0x31
#define SCECdErREAD             0x30
#define SCECdErPRM              0x22
#define SCECdErILI              0x21
#define SCECdErIPI              0x20
#define SCECdErCUD              0x14
#define SCECdErNORDY            0x13
#define SCECdErNODISC           0x12
#define SCECdErOPENS            0x11
#define SCECdErCMD              0x10
#define SCECdErABRT             0x01
#define SCECdErREADCF           0xfd
#define SCECdErREADCFR          0xfe
#define SCECdErSFRMTNG          0x38

/*
 * Macros for sceCdGetDiskType()
 */
#define SCECdIllgalMedia        0xff    /* SCE's spelling */
#define SCECdIllegalMedia       0xff
#define SCECdDVDV               0xfe
#define SCECdCDDA               0xfd
#define SCECdPS2DVD             0x14
#define SCECdPS2CDDA            0x13
#define SCECdPS2CD              0x12
#define SCECdPSCDDA             0x11
#define SCECdPSCD               0x10
#define SCECdDETCT              0x01
#define SCECdNODISC             0x00
#define SCECdUNKNOWN            0x05
#define SCECdGDTFUNCFAIL        (-1)

/*
 * CD-ROM Primitive Commands
 */

/*
 * Interrupts
 */
#define CdlNoIntr       0x00    /* No interrupt */
#define CdlDataReady    0x01    /* Data Ready */
#define SCECdComplete   0x02    /* Command Complete */
#define CdlAcknowledge  0x03    /* Acknowledge (reserved) */
#define CdlDataEnd      0x04    /* End of Data Detected */
#define CdlDiskError    0x05    /* Error Detected */
#define SCECdNotReady   0x06    /* Drive Not Ready */

/*
 * Status Contents
 */
#define SCECdStatShellOpen      0x01    /* once shell open */
#define SCECdStatStop           0x00    /* Stop */
#define SCECdStatSpin           0x02    /* spindle motor rotating */
#define SCECdStatRead           0x06    /* reading data sectors */
#define SCECdStatPause          0x0a    /* pause */
#define SCECdStatSeek           0x12    /* seeking */
#define SCECdStatEmg            0x20    /* error detected */

/*
 * Library Macros
 */
#ifndef btoi
#define btoi(b)         ((b)/16*10 + (b)%16)      /* BCD to int */
#endif
#ifndef itob
#define itob(i)         ((i)/10*16 + (i)%10)      /* int to BCD */
#endif

/*
 *      Position
 */
#define CdlMAXTOC       100

/*
 *      Callback Reason
 */
#define SCECdFuncRead           1
#define SCECdFuncReadCDDA       2
#define SCECdFuncGetToc         3
#define SCECdFuncSeek           4
#define SCECdFuncStandby        5
#define SCECdFuncStop           6
#define SCECdFuncPause          7
#define SCECdFuncBreak          8

typedef void (*CdlCB)(uint8_t, uint8_t *);

/*
 *      CD and DVD Read Mode
 */
typedef struct {
        uint8_t trycount;       /* trycount */
        uint8_t spindlctrl;     /* spindlctrl */
        uint8_t datapattern;    /* datapattern */
        uint8_t pad;            /* pad */
} sceCdRMode;

/*
 *      Location
 */
typedef struct {
        uint8_t minute;         /* minute (BCD) */
        uint8_t second;         /* second (BCD) */
        uint8_t sector;         /* sector (BCD) */
        uint8_t track;          /* track (void) */
} sceCdlLOCCD;

/*
 * CdInit Mode
 */
#define SCECdINIT       0x00    /* disk chk */
#define SCECdINoD       0x01    /* disk no chk */
#define SCECdEXIT       0x05    /* cdvd exit */

/*
 *      Low Level File System for CdSearchFile()
 */
#define CdlMAXFILE      64      /* max number of files in a directory */
#define CdlMAXDIR       128     /* max number of total directories */
#define CdlMAXLEVEL     8       /* max levels of directories */

typedef struct {
        uint32_t lsn;           /* file location */
        uint32_t size;          /* file size */
        char     name[16];      /* file name (body) */
        uint8_t  date[8];       /* date */
        uint32_t flag;          /* file_flag */
} sceCdlFILE;

/*
 *      RTC
 */
typedef struct {
        uint8_t stat;           /* status */
        uint8_t second;         /* second */
        uint8_t minute;         /* minute */
        uint8_t hour;           /* hour */

        uint8_t pad;            /* pad */
        uint8_t day;            /* day */
        uint8_t month;          /* month */
        uint8_t year;           /* year */
} sceCdCLOCK;

/*
 *      Stream
 */
/*  Stream mode  */
#define STMNBLK         0
#define STMBLK          1
/*  Stream Init Devctl() */
typedef struct {
        uint32_t bufmax;
        uint32_t bankmax;
        uint32_t iop_bufaddr;
} sceCdStmInit;

/*
 *      Media mode
 */
#define SCECdCD         1
#define SCECdDVD        2

/*
 * Macros for sceCdTrayReq
 */
#define SCECdTrayOpen   0       /* Tray Open */
#define SCECdTrayClose  1       /* Tray Close */
#define SCECdTrayCheck  2       /* Tray Check */

/*
 *      EE Read mode
 */
#define SCECdNoCheckReady       0x00000001
#define SCECdNoWriteBackDCache  0x00000002

/*
 *      Prototypes
 */
#ifdef __cplusplus
extern "C" {
#endif

sceCdlLOCCD *sceCdIntToPos(int i, sceCdlLOCCD *p);
int sceCdPosToInt(sceCdlLOCCD *p);
int sceCdSearchFile(sceCdlFILE *fp, const char *name);
int sceCdLayerSearchFile(sceCdlFILE *fp, const char *name, int layer);
int sceCdRead(uint32_t lbn, uint32_t sectors, void *buf, sceCdRMode *mode);
int sceCdReadIOPm(uint32_t lbn, uint32_t sectors, void *buf, sceCdRMode *mode);
int sceCdReadChain(uint32_t *read_tag, sceCdRMode *mode);
int *sceCdCallback(void (*func)(int));
int *sceCdPOffCallback(void (*func)(void *), void *addr);
int sceCdTrayReq(int param, uint32_t *traychk);
uint32_t sceCdGetReadPos(void);
int sceCdSync(int mode);
int sceCdInit(int init_mode);
int sceCdInitEeCB(int cb_prio, void *stack_addr, int stack_size);
int sceCdDiskReady(int mode);
int sceCdGetError(void);
int sceCdGetDiskType(void);
int sceCdGetDiskType2(void);

int sceCdStatus(void);
int sceCdBreak(void);

int sceCdGetToc(uint8_t *toc);
int sceCdSeek(uint32_t lbn);
int sceCdStandby(void);
int sceCdStop(void);
int sceCdPause(void);

int sceCdStInit(uint32_t bufmax, uint32_t bankmax, uint32_t iop_bufaddr);
int sceCdStStart(uint32_t lbn, sceCdRMode *mode);
int sceCdStSeek(uint32_t lbn);
int sceCdStSeekF(uint32_t lbn);
int sceCdStStop(void);
int sceCdStRead(uint32_t size, uint32_t *buf, uint32_t mode, uint32_t *err);
int sceCdStPause(void);
int sceCdStResume(void);
int sceCdStStat(void);
int sceCdReadClock(sceCdCLOCK *rtc);
int sceCdMmode(int media);
int sceCdChangeThreadPriority(int prio);
int sceCdPowerOff(int *stat);
uint32_t sceCdSetEEReadMode(uint32_t mode);
int sceCdReadDvdDualInfo(int *on_dual, uint32_t *layer1_start);

/* sceCdGetErxEntries and the ERX module table don't exist yet at 2.4 -- see
 * libcdvd.a's own member list (no libcdvd_entry.o/erxexport.o).  This is
 * only the ERX-module part of libcdvd's real growth between 2.4 and 3.0.3
 * (51 vs 73 members); the rest still needs its own scoping pass. */
int sceCdDriveCheckForErxLoading(int *rdy, uint32_t *dtype);

int sceCdReadCDDA(uint32_t lbn, uint32_t sectors, void *buf, sceCdRMode *mode);
int sceCdCtrlADout(int param, int *stat);
int sceCddaStInit(uint32_t bufmax, uint32_t bankmax,
                  uint32_t iop_bufaddr, int datapattern);
int sceCddaStStart(uint32_t lbn, sceCdRMode *mode);
int sceCddaStSeek(uint32_t lbn);
int sceCddaStSeekF(uint32_t lbn);
int sceCddaStStop(void);
int sceCddaStRead(uint32_t size, uint32_t *buf, uint32_t mode, uint32_t *err);
int sceCddaStStat(void);
/* exported by the 3.0.3 library but not declared by the SCE header: */
int sceCddaStPause(void);
int sceCddaStResume(void);
int sceCdNcmdDiskReady(void);

#ifdef __cplusplus
}
#endif /* _LANGUAGE_C_PLUS_PLUS */

#endif /* _LIBCDVD_H */
