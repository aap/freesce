/* exit.c -- libkernl member exit.o, at its genuine 2.4.2 shape
 * (DTL-S2324, "PsIIlibkernl2420").  NEW at 2.4, no 1.0/2.0
 * counterpart.
 *
 * The four public program-transition entry points -- Exit, ExecPS2,
 * LoadExecPS2, ExecOSD -- move OUT of klib.o's raw syscall table and
 * become wrappers here; klib.o keeps the same four slots (4, 7, 6,
 * 123) under underscored names (_Exit/_ExecPS2/_LoadExecPS2/
 * _ExecOSD).  At 2.4.2 the wrappers are MINIMAL: each runs
 * TerminateLibrary (a tail call into tlbfunc.o's InitTLB, restoring
 * the TLB to its boot shape before handing the machine over) and
 * passes its arguments STRAIGHT THROUGH to the raw slot -- there is
 * no SetArg, no kernel-side argument marshalling, no _kExecArg use,
 * and no kernel-memcpy install at this vintage.  All of that arrives
 * with the 2.5-era rebuild: the sce_24 reference disc's exit.o
 * ("PsIIlibkernl2540", byte-identical to 3.0.3's) grows the
 * SetArg/kCopy/setup machinery -- that version of this file is in git
 * history (c1e0851..) and serves Milestone 3 unchanged.
 *
 * The three never-return wrappers end in frame-restored sibling calls
 * to the raw slots; ExecPS2 returns _ExecPS2's value through a plain
 * jal.  TerminateLibrary is static here (2.5 exports it).
 *
 * Reversed from SDK 2.4.2's libkernl.a(exit.o); parity compiler
 * 2.9-ee-991111 (make kernl-check).
 */
#include "libkernl.h"
#include "eekernel.h"

extern int InitTLB(void);	/* tlbfunc.c */

/* klib.c's renamed raw slots.  Deliberately NOT noreturn: the
 * reference's own callers fall through after them. */
extern void _Exit(int status);
extern int _ExecPS2(void *entry, void *gp, int num_args, char *args[]);
extern void _LoadExecPS2(const char *path, int argc, char *argv[]);
extern void _ExecOSD(int num_args, char *args[]);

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

static void
TerminateLibrary(void)
{
	InitTLB();
}

int
ExecPS2(void *entry, void *gp, int num_args, char *args[])
{
	TerminateLibrary();
	return _ExecPS2(entry, gp, num_args, args);
}

void
LoadExecPS2(const char *path, int argc, char *argv[])
{
	TerminateLibrary();
	_LoadExecPS2(path, argc, argv);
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
	TerminateLibrary();
	_ExecOSD(num_args, args);
}

#endif
