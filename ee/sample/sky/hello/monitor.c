/*
 * Minimal monitor libc for the SKY simulator: printf(), atexit(),
 * exit() on the simulator's break ABI (see mips.igen break dispatch):
 *
 *   break 0xffff2   printf(fmt, arg): fmt in $a0, ONE int arg in $a1
 *                   (the sim prints with the host printf and returns,
 *                   so only %d/%u/%x-style single-int formats make sense)
 *   break 0xffff0   halt, process exit code 0
 *   break 0xfffff   halt, process exit code 15
 *   break 0xffff1   load the next program (multiphase mode)
 *
 * On real hardware the SDK gets printf from the OSDSYS ROM libc
 * exports and exit from libkernl; a free libc (newlib) is in progress.
 * Until it lands, programs that print on the simulator link this file.
 */

#include <stdarg.h>

extern void _sky_printf(const char *fmt, int arg);	/* monitor_s.s */
extern void _sky_halt(int status);			/* monitor_s.s */

static void (*exit_fns[32])(void);
static int n_exit_fns;

int
printf(const char *fmt, ...)
{
	va_list ap;
	int arg;

	va_start(ap, fmt);
	arg = va_arg(ap, int);
	va_end(ap);
	_sky_printf(fmt, arg);
	return 0;
}

int
atexit(void (*fn)(void))
{
	if (n_exit_fns == 32)
		return -1;
	exit_fns[n_exit_fns++] = fn;
	return 0;
}

void
exit(int status)
{
	/* LIFO: crt0 registered _fini first, so it runs last */
	while (n_exit_fns)
		exit_fns[--n_exit_fns]();
	_sky_halt(status);
	for (;;)
		;
}

/* ---- link-satisfying stubs for libgcc's C++ EH frame code ---- */
/*
 * gcc 2.9's libgcc frame.o (pulled in by C++ objects) references
 * malloc/free/abort/strcmp/strlen/memset.  The EH frame path is never
 * taken on SKY -- freesce crtbegin's frame_dummy does not register
 * frames -- but the symbols must exist at link time.  A real libc
 * (newlib) will replace these.
 */

void *
malloc(unsigned int n)
{
	return 0;
}

void
free(void *p)
{
}

void
abort(void)
{
	_sky_halt(1);
	for (;;)
		;
}

int
strcmp(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return (unsigned char)*a - (unsigned char)*b;
}

unsigned int
strlen(const char *s)
{
	unsigned int n;

	for (n = 0; *s; s++)
		n++;
	return n;
}

void *
memset(void *d, int c, unsigned int n)
{
	unsigned char *p = d;

	while (n--)
		*p++ = c;
	return d;
}
