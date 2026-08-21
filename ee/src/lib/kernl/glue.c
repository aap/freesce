/* glue.c -- newlib's bare-metal backend (open/close/read/write/...),
 * VSync/VSyncSleepThread, and the two debug helpers putnum/get_mem_info:
 * everything 1.0's glue.o exports, all in one object because that is
 * SCE's own layout.
 *
 * 1.0 is more primitive than the later SDKs freesce was first written
 * against: there is no DIntr()/EIntr() wrapper pair yet (VSync touches
 * INTC_STAT unprotected; sbrk brackets its critical section with raw
 * di/ei, same idiom as eestub.c's sceOpen), no sceResetttyinit() (an
 * IOP-reboot recovery hook added later), and no VSync2/SetVSyncFlag
 * (stay in VSync2.c, a separate, later member).
 *
 * There is no file system behind this backend -- open/stat/unlink set
 * EIO and fail, close/ioctl/lseek fail without touching errno. Files
 * come from the sceOpen() family (libdev's contract, eestub.o/
 * filestub.o) which applications call directly. write/read exist only
 * to make stdio work: write takes fd 1/2, read takes fd 0, and the
 * first of either opens the TTY (sceTtyInit) and remembers it in one
 * shared flag, same as SCE's.
 *
 * Reconstructed from SCE's 1.0 glue.o (DTL-S12000).
 */
#include <sys/stat.h>
#include "libkernl.h"
#include "eekernel.h"
#include <errno.h>

extern int _end;

int sceTtyInit(void);
int sceTtyRead(void *buf, unsigned int len);
int sceTtyWrite(const void *buf, unsigned int len);
extern int SetHeap(int flag, void *unused);
extern void print(const char *s);

/* Explicit `= 0` initializers, not tentative definitions: SCE's object
 * has these three in .data (in this order) with no .bss at all, which
 * only happens if every one of them is a real initialized definition. */
static int ttyinit = 0;
static int vsyncsleepthread = 0;
static char *heap_ptr = (char *)&_end;

/* ------------------------------------------------------------------ *
 * VSync
 * ------------------------------------------------------------------ */

/* Switches VSync() from busy-spinning INTC_STAT to a kernel syscall that
 * presumably parks the calling thread instead; which syscall this is
 * hasn't been identified beyond its number (31) -- ps2sdk's syscall
 * table, which reflects later SDKs, does not name it either. */
int
VSyncSleepThread(void)
{
	vsyncsleepthread = 1;
	return 1;
}

#ifdef FREESCE_SKY_STUBS

int
VSync(void)
{
	/* Nothing raises VBLANK_START in the simulator, so the poll below
	 * would never return.  Report the field as already elapsed. */
	return 0;
}

#else

/* The reference falls off the end of both paths without an explicit
 * return: the syscall path returns whatever syscall 31 leaves in $2
 * (deliberate -- see VSyncSleepThread), and the spin path returns
 * whatever INTC_STAT's address happens to still be in $2, which is not
 * 0.  Neither is a documented return value; both are transcribed as
 * found rather than "fixed" to return something meaningful. */
int
VSync(void)
{
	if(vsyncsleepthread){
		register int r __asm__("$2");

		__asm__ volatile(
			"li $3, 31\n\t"
			"syscall"
			: "=r"(r)
			:
			: "$3");
		return r;
	}

	*_FS_INTC_STAT = _FS_INTC_VB_ON;
	while((*_FS_INTC_STAT & _FS_INTC_VB_ON) == 0)
		;
	*_FS_INTC_STAT = _FS_INTC_VB_ON;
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

void *
sbrk(int incr)
{
	char *old, *new;
	char *limit;

	limit = (char *)SetHeap(1, 0);
	__asm__("di");
	old = heap_ptr;
	new = old + incr;
	if(limit < new){
		errno = ENOMEM;
		__asm__("ei");
		return (void *)-1;
	}
	heap_ptr = new;
	__asm__("ei");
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
