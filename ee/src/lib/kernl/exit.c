/* exit.c -- libkernl member exit.o.  NEW at 2.4, no 1.0/2.0
 * counterpart (content already 3.0.3-identical, so this landing
 * serves Milestone 3 unchanged).
 *
 * The four public program-transition entry points -- Exit, ExecPS2,
 * LoadExecPS2, ExecOSD -- move OUT of klib.o's raw syscall table and
 * become real wrappers here; klib.o keeps the same four slots (4, 7,
 * 6, 123) under underscored names (_Exit/_ExecPS2/_LoadExecPS2/
 * _ExecOSD, renamed in klib.c as part of this landing).  What the
 * wrappers add:
 *
 *  - SetArg marshals the program arguments into the kernel-side
 *    argument area tlbfunc.o discovered (_kExecArg =
 *    GetEntryAddress(3)): 16 pointer slots at the front (argc is
 *    clamped to 15), string bytes packed from +64, all written
 *    through Copy (syscall 90) -- which SetArg first (re)installs as
 *    this object's own byte-copying kCopy via setup (116), because
 *    the kernel side must do the writing.  It returns the packed
 *    filename's kernel address, which LoadExecPS2 passes as the path.
 *  - TerminateLibrary tail-calls InitTLB (tlbfunc.o): restore the
 *    TLB to its boot shape before handing the machine over.
 *  - Exit/LoadExecPS2/ExecOSD never return, and their final
 *    _Exit/_LoadExecPS2/_ExecOSD calls are frame-restored sibling
 *    calls (j after the epilogue); ExecPS2 does return, so its
 *    _ExecPS2 call is a plain jal whose value flows back.
 *
 * The argv the kernel sees is _kExecArg + one slot: slot[0] is the
 * program name (ExecPS2/ExecOSD pass "" -- the object's whole
 * .rodata is that one empty string), slots[1..] the caller's args.
 *
 * Reversed from SDK 2.4's libkernl.a(exit.o); parity compiler
 * 2.9-ee-991111 (make kernl-check).
 */
#include <string.h>
#include "libkernl.h"
#include "eekernel.h"

extern void *_kExecArg;		/* tlbfunc.c */
extern int InitTLB(void);	/* tlbfunc.c */

/* klib.c's renamed raw slots.  Deliberately NOT noreturn: the
 * reference's own callers fall through after them. */
extern void _Exit(int status);
extern int _ExecPS2(void *entry, void *gp, int num_args, char *args[]);
extern void _LoadExecPS2(const char *path, int argc, char *argv[]);
extern void _ExecOSD(int num_args, char *args[]);

static int kCopy(unsigned char *dst, const unsigned char *src,
		 uint32_t len);

struct sysent {
	int   val;
	void *addr;
};

#ifdef FREESCE_SKY_STUBS

/* No kernel to hand the machine back to on the simulator: Exit stops
 * the simulation (see klib.c's old SKY Exit, moved here), the other
 * transitions can only spin.  break encodings as in klib.c. */

void
Exit(int n)
{
	(void)n;
	__asm__ volatile("break 0x3ff,0x3f0" ::: "memory");
	for(;;)
		;
}

int
ExecPS2(void *entry, void *gp, int num_args, char *args[])
{
	(void)entry; (void)gp; (void)num_args; (void)args;
	return 0;
}

void
LoadExecPS2(const char *path, int argc, char *argv[])
{
	(void)path; (void)argc; (void)argv;
	for(;;)
		;
}

void
ExecOSD(int num_args, char *args[])
{
	(void)num_args; (void)args;
	for(;;)
		;
}

#else

static struct sysent SysEntry[1] = {
	{ 0x5a, kCopy },
};

/* raw kernel-memcpy syscall, 90 -- backed by this object's own kCopy
 * once SetArg has installed it. */
static int
Copy(void *dst, const void *src, int len)
{
	return _fs_sc3(90, (int)dst, (int)src, len);
}

/* Installed INTO the kernel as the handler for syscall 90.  Unlike
 * alarm.c/tlbfunc.c's word-copying kCopy, this one copies BYTES --
 * SetArg packs strings at unaligned offsets. */
static int
kCopy(unsigned char *dst, const unsigned char *src, uint32_t len)
{
	uint32_t i;

	i = 0;
	if (len) {
		do {
			*dst++ = *src++;
			i++;
		} while (i < len);
	}
	return 0;
}

static void
setup(int num, void *handler)
{
	_fs_sc2(116, num, (int)handler);
}

static char *
SetArg(const char *filename, int argc, char *argv[])
{
	struct sysent *sp = SysEntry;
	char *slot = _kExecArg;
	char *wp = slot + 64;
	char *start = wp;
	char **p;
	int n;

	setup(SysEntry[0].val, sp->addr);
	if (argc >= 16)
		argc = 15;
	Copy(slot, &wp, 4);
	slot += 4;
	n = strlen(filename) + 1;
	Copy(wp, filename, n);
	wp += n;
	if (argc > 0) {
		p = argv;
		do {
			Copy(slot, &wp, 4);
			slot += 4;
			argc--;
			n = strlen(*p) + 1;
			Copy(wp, *p, n);
			p++;
			wp += n;
		} while (argc != 0);
	}
	return start;
}

static void
TerminateLibrary(void)
{
	InitTLB();
}

int
ExecPS2(void *entry, void *gp, int num_args, char *args[])
{
	SetArg("", num_args, args);
	TerminateLibrary();
	return _ExecPS2(entry, gp, num_args, (char **)_kExecArg + 1);
}

void
LoadExecPS2(const char *path, int argc, char *argv[])
{
	char *kpath;

	kpath = SetArg(path, argc, argv);
	TerminateLibrary();
	_LoadExecPS2(kpath, argc, (char **)_kExecArg + 1);
}

void
Exit(int status)
{
	TerminateLibrary();
	_Exit(status);
}

void
ExecOSD(int num_args, char *args[])
{
	SetArg("", num_args, args);
	TerminateLibrary();
	_ExecOSD(num_args, (char **)_kExecArg + 1);
}

#endif
