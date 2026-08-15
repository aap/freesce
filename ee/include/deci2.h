/*
 * deci2.h -- user side of the DECI2 host/target protocol.
 *
 * freesce replacement for the SDK header of the same name.  No deliberate
 * differences.
 *
 * DECI2 multiplexes several protocols over one host link; a program opens
 * a protocol number, gets a socket back, and is called at its handler for
 * every READ/WRITE/DONE event on it.  libkernl's own TTY (protocol 0x210)
 * is the reason this exists in a freestanding SDK: it is what carries
 * printf output to the host.
 *
 * kputs() is not in the SDK's header but is exported by its deci2.o, and
 * kprintf() calls it; declared here so the two agree.
 */

#ifndef _DECI2_H
#define _DECI2_H

#ifdef __cplusplus
extern "C" {
#endif

/* the eight bytes every DECI2 packet starts with */
typedef struct {
    unsigned short len;         /* whole packet, header included          */
    unsigned short rsvd;
    unsigned short proto;       /* protocol number                        */
    unsigned char  src;         /* 'E' = EE, 'I' = IOP, 'H' = host        */
    unsigned char  dest;
} sceDeci2Hdr;

/* `event' as passed to a protocol handler */
#define DECI2_READ      1
#define DECI2_READDONE  2
#define DECI2_WRITE     3
#define DECI2_WRITEDONE 4
#define DECI2_CHSTATUS  5
#define DECI2_ERROR     6

/* error codes */
#define DECI2_ERR_INVALID       -1  /* invalid argument                   */
#define DECI2_ERR_INVALSOCK     -2  /* invalid socket descriptor          */
#define DECI2_ERR_ALREADYUSE    -3  /* protocol number already used       */
#define DECI2_ERR_MFILE         -4  /* too many open protocols            */
#define DECI2_ERR_INVALADDR     -5  /* invalid address for buffer         */
#define DECI2_ERR_PKTSIZE       -6  /* buffer is too small                */
#define DECI2_ERR_WOULDBLOCK    -7  /* would block though asynchronous    */
#define DECI2_ERR_ALREADYLOCK   -8  /* already locked                     */
#define DECI2_ERR_NOTLOCKED     -9  /* not locked                         */
#define DECI2_ERR_NOROUTE       -10 /* no route to host                   */
#define DECI2_ERR_NOSPACE       -11 /* no room left on the manager        */
#define DECI2_ERR_INVALHEAD     -12 /* invalid DECI2 header               */

int  sceDeci2Open(unsigned short protocol, void *opt,
                  void (*handler)(int event, int param, void *opt));
int  sceDeci2Close(int s);
int  sceDeci2ReqSend(int s, char dest);
void sceDeci2Poll(int s);
int  sceDeci2ExRecv(int s, void *buf, unsigned short len);
int  sceDeci2ExSend(int s, void *buf, unsigned short len);
int  sceDeci2ExReqSend(int s, char dest);
int  sceDeci2ExLock(int s);
int  sceDeci2ExUnLock(int s);

/* not in the SDK's deci2.h; its deci2.o exports it and kprintf calls it */
int  kputs(const char *s);

#ifdef __cplusplus
}
#endif

#endif /* _DECI2_H */
