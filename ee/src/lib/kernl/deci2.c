/* deci2.c -- user side of the DECI2 protocol, over Deci2Call (syscall 124).
 *
 * Every entry here is the same shape: pack the arguments into a word array
 * on the stack and hand the kernel a function number and a pointer to it.
 * The kernel's DECI2 manager does the work; nothing is interpreted here.
 * Function numbers are the ones SCE's deci2.o passes, read off the object
 * (10 entries -- grpopen/grpclose are a later-SDK addition, not part of
 * this shape):
 *
 *	 1 open	  2 close      3 reqsend     4 poll     16 kputs
 *	-5 exrecv       -6 exsend      -7 exreqsend  -8 exlock  -9 exunlock
 *
 * The "Ex" calls are negative the way libkernl's interrupt-context syscalls
 * are: a sign, not an arithmetic negation of the plain form (exrecv is -5
 * where reqsend is 3).
 *
 * 2.0 vs 1.0 (this member is a carryover, 9 of 10 functions 0/9 byte-
 * identical): only sceDeci2Open changed.  1.0's args[] is a 4-word
 * stack array with only 3 words (protocol, opt, handler) ever written
 * -- the reference passes whatever garbage happens to be on the stack
 * as the 4th word (no .bss/.data at all in 1.0's deci2.o, so there is
 * no work-area allocation to point it at; see issues.txt #16).  2.0
 * adds a real 4th argument: a pointer to a genuine 36-byte .bss buffer
 * (the object's own symbol table names it `userarea`), OR'd with
 * SCE_NOWBDC (0x20000000, "not write back d-cache" -- sifdev.h already
 * had this constant defined from an earlier session, unused until now)
 * to mark it uncached before handing it to the DECI2 manager.  The
 * other 9 functions (and kputs) are untouched from 1.0.
 *
 * 2.4 diff-forward (verified 2026-08-26): ZERO-DIFF carryover.  The
 * real 2.4 deci2.o is byte-identical to 2.0's in every section
 * (.text/.data/.rodata/.bss and all relocations, extracted-object
 * diff), and this source verifies 10/10 EXACT against the 2.4
 * reference directly (memberdiff vs /usr/local/sce_24's extracted
 * member) -- the first of the 15 wrongly-scoped "needs real
 * diff-forward work" members to turn out genuinely free.
 *
 * Reversed from DTL-S12010 libkernl.a(deci2.o); built with
 * 2.9-ee-990721 (make kernl-check).
 */
#include "libkernl.h"
#include "sifdev.h"
#include <deci2.h>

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

static u_char userarea[36] __attribute__((aligned(8)));

int
sceDeci2Open(unsigned short protocol, void *opt,
	     void (*handler)(int event, int param, void *opt))
{
	int args[4];

	args[0] = protocol;
	args[1] = (int)opt;
	args[2] = (int)handler;
	args[3] = (int)userarea | SCE_NOWBDC;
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
