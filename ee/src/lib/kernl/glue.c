/* glue.c -- newlib's bare-metal backend (open/close/read/write/...),
 * VSync/VSync2, and the two debug helpers putnum/get_mem_info:
 * everything 2.0's glue.o exports, all in one object because that is
 * SCE's own layout.  Carryover member, 0/9 byte-identical to 1.0's
 * shape -- see LIBKERNL-PLAN.md's Milestone 1.5 glue.o RESULTS.
 *
 * There is no file system behind this backend -- open/stat/unlink set
 * EIO and fail, close/ioctl/lseek fail without touching errno. Files
 * come from the sceOpen() family (filestub.o's sce* front end, which
 * absorbed eestub.o's device-table role entirely at 2.0 -- see
 * filestub.c) which applications call directly. write/read exist only
 * to make stdio work: write takes fd 1/2, read takes fd 0, and the
 * first of either opens the TTY (sceTtyInit) and remembers it in one
 * shared flag, same as SCE's.
 *
 * Reconstructed from SCE's 2.0 glue.o (DTL-S12010); built with
 * 2.9-ee-990721 (make kernl-check).
 */
#include <sys/stat.h>
#include "libkernl.h"
#include "eekernel.h"
#include <errno.h>

extern int _end;

int sceTtyInit(void);
int sceTtyRead(void *buf, unsigned int len);
int sceTtyWrite(const void *buf, unsigned int len);
extern void print(const char *s);

/* Explicit `= 0` initializer, not a tentative definition: SCE's object
 * has these two in .data (in this order) with no .bss at all, which
 * only happens if both are real initialized definitions. */
static int ttyinit = 0;
static char *heap_ptr = (char *)&_end;

/* ------------------------------------------------------------------ *
 * VSync / VSync2
 * ------------------------------------------------------------------ */

#ifdef FREESCE_SKY_STUBS

int
VSync(void)
{
	/* Nothing raises VBLANK_START in the simulator, so the poll below
	 * would never return.  Report the field as already elapsed. */
	return 0;
}

int64_t
VSync2(void)
{
	return 0;		/* no vblank in the simulator; see VSync above */
}

#else

/* 1.0's VSync had a second, syscall-based path (see VSyncSleepThread
 * in git history) selected by a static flag; 2.0 drops it entirely --
 * this member no longer exports VSyncSleepThread at all, and VSync is
 * back to a plain, unconditional busy-poll.  VSync2 is 2.0's
 * replacement: it additionally asks the kernel to raise `flag0` at
 * vblank start via SetVSyncFlag, so the poll below cannot be left
 * waiting for an INTC edge that already came and went. */
int
VSync(void)
{
	*_FS_INTC_STAT = _FS_INTC_VB_ON;
	while((*_FS_INTC_STAT & _FS_INTC_VB_ON) == 0)
		;
	*_FS_INTC_STAT = _FS_INTC_VB_ON;
	return _FS_INTC_VB_ON;
}

/* Unlike VSync2.c's older draft (moved to 2.4-forward/, wrong for 2.0
 * -- see its own note there), the reference does NOT bracket the
 * INTC_STAT writes with DIntr()/EIntr() at all, only zeroes `flag0`
 * before the call (not `flag1`), and returns `flag1` itself rather
 * than a hardcoded 0 -- the kernel is presumably expected to fill it
 * in regardless of which exit path is taken. Transcribed as found. */
int64_t
VSync2(void)
{
	int flag0;
	int64_t flag1;

	flag0 = 0;
	SetVSyncFlag(&flag0, (int *)&flag1);

	*_FS_INTC_STAT = _FS_INTC_VB_ON;
	while((*_FS_INTC_STAT & _FS_INTC_VB_ON) == 0)
		if(flag0)
			break;
	*_FS_INTC_STAT = _FS_INTC_VB_ON;

	return flag1;
}

#endif

/* ------------------------------------------------------------------ *
 * newlib's bare-metal backend
 * ------------------------------------------------------------------ */

int
write(int fd, const void *buf, unsigned int len)
{
	if((unsigned)(fd - 1) >= 2)	/* stdout and stderr only */
		goto fail;
	if(!ttyinit){
		if(sceTtyInit() == 0)
			goto fail;
		ttyinit = 1;
	}
	return sceTtyWrite(buf, len);
fail:
	return -1;
}

int
read(int fd, void *buf, unsigned int len)
{
	if(fd != 0)			/* stdin only */
		goto fail;
	if(!ttyinit){
		if(sceTtyInit() == 0)
			goto fail;
		ttyinit = 1;
	}
	return sceTtyRead(buf, len);
fail:
	return -1;
}

int
open(const char *path, int flags, int mode)
{
	(void)path; (void)flags; (void)mode;
	errno = EIO;
	return -1;
}

int
close(int fd)
{
	(void)fd;
	return -1;
}

int
ioctl(int fd, int req, void *arg)
{
	(void)fd; (void)req; (void)arg;
	return -1;
}

int
lseek(int fd, int offset, int whence)
{
	(void)fd; (void)offset; (void)whence;
	return -1;
}

/* 1.0 called SetHeap(1, 0) for the limit and bracketed the critical
 * section with a bare unconditional di/ei (no diei.o yet).  2.0
 * queries EndOfHeap() instead (a real syscall, freesce already has
 * this as its own member) and verifies the disable actually took hold
 * before proceeding, the same DIntr-shaped bracket this session's
 * cache.c/tty.c already use -- except the failure path's `ei` stays
 * unconditional, an inconsistency versus the success path's
 * conditional `ei` that is SCE's own, reproduced as observed. */
void *
sbrk(int incr)
{
	char *old, *new;
	char *limit;
	int en;

	en = _fs_eie();
	if(en){
		do {
			__asm__ volatile("di\n\tsync.p" ::: "memory");
		} while(_fs_eie());
	}
	limit = (char *)EndOfHeap();
	old = heap_ptr;
	new = old + incr;
	if(limit < new){
		errno = ENOMEM;
		__asm__ volatile("ei" ::: "memory");
		return (void *)-1;
	}
	heap_ptr = new;
	if(en)
		__asm__ volatile("ei" ::: "memory");
	return old;
}

int
isatty(int fd)
{
	(void)fd;
	return 1;
}

/* Only these two fields: the reference does not zero the rest of the
 * caller's struct first, so neither does this -- matches SCE, not the
 * safer-but-different behaviour the 2.4-era fstat.c this replaces had
 * (a memset() up front). Newlib's stdio reads st_blksize to size its
 * buffer, which is presumably why SCE bothered zeroing it specifically
 * rather than leaving it as whatever garbage the caller's struct had. */
int
fstat(int fd, struct stat *st)
{
	(void)fd;
	st->st_blksize = 0;
	st->st_mode = S_IFCHR;
	return 0;
}

int
getpid(void)
{
	return 1;
}

int
kill(int pid, int sig)
{
	if(pid == 1)
		Exit(sig);
	return 0;
}

int
stat(const char *path, struct stat *st)
{
	(void)path; (void)st;
	errno = EIO;
	return -1;
}

int
unlink(const char *path)
{
	(void)path;
	errno = EIO;
	return -1;
}

/* ------------------------------------------------------------------ *
 * debug helpers -- not part of any public header, exported by the
 * object anyway; presumably early boot/error-path output that predates
 * kprintf() being available.
 * ------------------------------------------------------------------ */

void
putnum(unsigned int n)
{
	char buf[9];
	register char *p __asm__("$5");
	int i, d;

	p = buf;
	for(i = 7; i >= 0; i--){
		d = (n >> (i * 4)) & 0xf;
		*p = d < 10 ? '0' + d : 'a' + d - 10;
		p++;
	}
	*p = 0;
	print(buf);
}

void
get_mem_info(int *m)
{
	m[0] = 0x00200000;	/* total EE RAM: 2MB, an early-devkit figure */
	m[1] = 0;
	m[2] = 0;
}
