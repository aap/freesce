/* deci2.c -- user side of the DECI2 protocol, over Deci2Call (syscall 124).
 *
 * Every entry here is the same shape: pack the arguments into a word array
 * on the stack and hand the kernel a function number and a pointer to it.
 * The kernel's DECI2 manager does the work; nothing is interpreted here.
 * Function numbers are the ones SCE's deci2.o passes, read off the object:
 *
 *	 1 open	  2 close      3 reqsend     4 poll     16 kputs
 *	32 grpopen       33 grpclose
 *	-5 exrecv       -6 exsend      -7 exreqsend  -8 exlock  -9 exunlock
 *
 * The "Ex" calls are negative the way libkernl's interrupt-context syscalls
 * are: a sign, not an arithmetic negation of the plain form (exrecv is -5
 * where reqsend is 3).
 *
 * sceDeci2Open passes the kernel a fourth word the public prototype does not
 * mention: the uncached address of a 36-byte static work area, which is
 * where the manager keeps this program's socket bookkeeping.  SCE has
 * exactly one such area for the whole library, so opening a second protocol
 * reuses it; that is the original's behaviour and freesce keeps it rather
 * than inventing a per-socket pool the kernel might not expect.
 *
 * The area is uncached (| 0x20000000) because the manager writes it from
 * interrupt context behind the EE's back.
 */
#include "libkernl.h"
#include <deci2.h>

#define UNCACHED(p)	((int)(p) | 0x20000000)

#ifdef FREESCE_SKY_STUBS

/* No DECI2 manager behind the simulator: there is no host link to speak to
 * and syscall 124 is not implemented.  Fail every open so callers take
 * their error path; see tty.c, which does not go through DECI2 at all on
 * SKY. */

int sceDeci2Open(unsigned short protocol, void *opt,
		 void (*handler)(int, int, void *))
{
	(void)protocol; (void)opt; (void)handler;
	return DECI2_ERR_NOROUTE;
}

int  sceDeci2Close(int s)		{ (void)s; return DECI2_ERR_INVALSOCK; }
int  sceDeci2ReqSend(int s, char d)	{ (void)s; (void)d; return DECI2_ERR_INVALSOCK; }
void sceDeci2Poll(int s)		{ (void)s; }
int  sceDeci2GrpOpen(unsigned char g, void *opt, void (*h)(int, int, void *))
{
	(void)g; (void)opt; (void)h;
	return DECI2_ERR_NOROUTE;
}
int  sceDeci2GrpClose(int s)		{ (void)s; return DECI2_ERR_INVALSOCK; }
int  sceDeci2ExRecv(int s, void *b, unsigned short l)
					{ (void)s; (void)b; (void)l; return DECI2_ERR_INVALSOCK; }
int  sceDeci2ExSend(int s, void *b, unsigned short l)
					{ (void)s; (void)b; (void)l; return DECI2_ERR_INVALSOCK; }
int  sceDeci2ExReqSend(int s, char d)	{ (void)s; (void)d; return DECI2_ERR_INVALSOCK; }
int  sceDeci2ExLock(int s)		{ (void)s; return DECI2_ERR_INVALSOCK; }
int  sceDeci2ExUnLock(int s)		{ (void)s; return DECI2_ERR_INVALSOCK; }
int  kputs(const char *s)		{ (void)s; return -1; }

#else

int Deci2Call(int func, void *param);

/* Where the kernel keeps the DECI2 state for this program.  36 bytes is the
 * size of SCE's; the layout is the manager's business, not ours. */
static char userarea[36];

int
sceDeci2Open(unsigned short protocol, void *opt,
	     void (*handler)(int event, int param, void *opt))
{
	int args[4];

	args[0] = protocol;
	args[1] = (int)opt;
	args[2] = (int)handler;
	args[3] = UNCACHED(userarea);
	return Deci2Call(1, args);
}

int
sceDeci2Close(int s)
{
	int args[4];

	args[0] = s;
	return Deci2Call(2, args);
}

int
sceDeci2ReqSend(int s, char dest)
{
	int args[4];

	args[0] = s;
	args[1] = dest;
	return Deci2Call(3, args);
}

void
sceDeci2Poll(int s)
{
	int args[4];

	args[0] = s;
	Deci2Call(4, args);
}

/* Not in the SDK's deci2.h, but exported by its deci2.o.  A "group" is a
 * set of protocols the manager delivers together. */
int
sceDeci2GrpOpen(unsigned char grp, void *opt,
		void (*handler)(int event, int param, void *opt))
{
	int args[8];

	args[0] = grp;
	args[1] = (int)opt;
	args[2] = (int)handler;
	return Deci2Call(32, args);
}

int
sceDeci2GrpClose(int s)
{
	int args[4];

	args[0] = s;
	return Deci2Call(33, args);
}

int
sceDeci2ExRecv(int s, void *buf, unsigned short len)
{
	int args[4];

	args[0] = s;
	args[1] = (int)buf;
	args[2] = len;
	return Deci2Call(-5, args);
}

int
sceDeci2ExSend(int s, void *buf, unsigned short len)
{
	int args[4];

	args[0] = s;
	args[1] = (int)buf;
	args[2] = len;
	return Deci2Call(-6, args);
}

int
sceDeci2ExReqSend(int s, char dest)
{
	int args[4];

	args[0] = s;
	args[1] = dest;
	return Deci2Call(-7, args);
}

int
sceDeci2ExLock(int s)
{
	int args[4];

	args[0] = s;
	return Deci2Call(-8, args);
}

int
sceDeci2ExUnLock(int s)
{
	int args[4];

	args[0] = s;
	return Deci2Call(-9, args);
}

/* The manager's own "print this string" entry, which is how kprintf gets
 * its output out before -- or without -- the TTY protocol being up. */
int
kputs(const char *s)
{
	int args[4];

	args[0] = (int)s;
	return Deci2Call(16, args);
}

#endif
