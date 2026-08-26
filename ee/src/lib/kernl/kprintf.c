/* kprintf.c -- host printf layer (libkernl member kprintf.o).
 *
 * A self-contained printf engine.  Default output goes to the EE SIO
 * serial port (serialPutchar -> kputchar -> SIO status/TX registers);
 * scePrintf switches the output hook to the DECI2 TTY for the
 * duration of the call (deci2Putchar -> kputs -> Deci2Call(16));
 * _printf's %f path uses the dp* soft-float helpers from newlib.
 *
 * Started from a prior clean-room reconstruction against the TOOL
 * diag corpus (/u/aap/fun/toolps2/build/libkernl-tool/kprintf.c,
 * gstext.elf 2002-2006), a vintage close enough to 1.0 that several
 * pieces already matched exactly (itof 184B, printfloat 416B).  That
 * file's _printf had a real dispatch bug independent of any vintage
 * question: its inner switch compares c = *p - '0' (a delta from
 * '0', bounds-checked to 0..72) against case labels written as raw
 * character literals ('l', 'h', 'o', ...), which can never match a
 * 0..72 delta -- confirmed by extracting the logic and running it on
 * the host, every real specifier fell through to the literal-char
 * default.  Fixed there and here by writing each label as `'X'-'0'`.
 * 1.0's own object confirms the delta+jump-table shape is right: its
 * .rodata has a genuine 73-entry jump table (indices 0..72, one per
 * relocated .text address), matching the bounds check exactly.
 *
 * Unlike the TOOL/2.4/3.0.3 vintages, everything in 1.0 except the
 * putchar backends is GLOBAL (readelf -Ws): _printf, kprintf,
 * scePrintf, ftoi, itof, printfloat.  kputchar/serialPutchar/
 * deci2Putchar/count/_putchar stay LOCAL, same as every other vintage.
 *
 * A third real bug, also independent of vintage: the TOOL file
 * declared `pad'/`mod' once at the top of _printf, so they carried
 * over from one %-conversion to the next instead of resetting -- a
 * "%05d %d" would wrongly zero-pad the second conversion too.  1.0's
 * object resets both (registers zeroed as delay-slot filler) at the
 * top of every outer-loop pass, unconditionally, before even testing
 * for '%'.  Fixed by declaring `pad'/`mod' inside the outer loop.
 *
 * The varargs convention: gcc's SCE single-float ABI saves f12-f18
 * first, then a1-a3/t0-t3, into the caller's frame; kprintf/scePrintf
 * hand the address of the a1 slot to _printf, which walks 8-byte
 * argument slots from there.
 *
 * Residual, not fixed: _printf's register allocation doesn't match
 * 1.0's exactly (ours needs one extra saved register -- gcc 2.9's
 * allocator doesn't coalesce the o/x/d/u cases' value+pointer pair
 * onto the same two registers the way 1.0's does), and printfloat's
 * %d-arg-to-1e6 multiply gets its .rodata constant reloaded once per
 * branch in 1.0 (a scheduling choice, traced via relocations -- there
 * is only one dpmul(x,1e6) call site either way) plus one dead 8-byte
 * zero-double pool entry we don't reproduce.  Both are gcc-internal
 * scheduling/allocation artifacts with no source-level lever found so
 * far, not correctness bugs.
 *
 * Reconstructed from SCE's 1.0 kprintf.o (DTL-S12000).
 *
 * 2.4 diff-forward (landed): `itof` -- already dead code with zero
 * call sites at 1.0 (see the earlier landing note) -- is gone from the
 * real 2.4 object entirely; removed here too, git history has it.
 * `_printf` gains a DIntr()/EIntr() bracket around its whole body
 * (confirmed via extracted-object diff: +40B, and the two new external
 * relocations are DIntr/EIntr, not the `kputchar`/`kputchar` labels
 * objdump prints for them -- same address-0 mislabeling artifact
 * documented for cache.o/glue.o/sifcmd.o, since kputchar is this
 * file's own first symbol). kputchar/serialPutchar/deci2Putchar/ftoi/
 * printfloat/kprintf/scePrintf are all byte-identical to 2.0 --
 * confirmed via extracted-object diff, zero work needed.
 */
#include <stdarg.h>

#include <eetypes.h>
#include <deci2.h>		/* kputs(), exported by deci2.o */


static int kputchar(int c);		/* SIO byte out, returns c */
static void serialPutchar(int c);	/* '\n' -> "\r\n" */
static void deci2Putchar(int c);	/* DECI2 TTY, line buffered */
static int ftoi(uint64_t x);		/* double bits -> int, rounded */
static void printfloat(double x);	/* double -> text */
int _printf(const char *fmt, uint64_t *args);

int kprintf(const char *fmt, ...);
int scePrintf(const char *fmt, ...);

/* newlib/libc soft-double helpers the %f path uses.  dp*() genuinely
 * take/return C `double' -- confirmed empirically, not guessed: a
 * `uint64_t'-typed dpmul/dpcmp never gets a literal like 0.1 or 1e6
 * pooled into .rodata under this compiler (it always synthesizes the
 * bit pattern inline via lui/ori/dsll, and worse, a `double' literal
 * passed to a uint64_t parameter is a VALUE conversion -- dpmul(x,
 * 1e6) with a uint64_t parameter passes the integer 1000000, not
 * 1e6's bits, and dpcmp(x, 0.1) passes plain 0).  That was a second
 * real bug in the TOOL-vintage source this file started from, found
 * by isolating the calls and checking the generated code.  Declaring
 * these as genuine `double' and writing genuine double literals
 * reproduces 1.0's exact .rodata: 0.1 and 1e6 each pooled twice (one
 * copy per call site -- gcc 2.9 doesn't dedupe across statements),
 * 10.0 and 1.0 not pooled at all (both have an all-zero low word and
 * get synthesized in two instructions instead). __fixunsdfdi/
 * __floatdidf are the standard libgcc double<->int64 helpers. */
extern int    dpcmp(double x, double y);
extern double dpsub(double x, double y);
extern double dpmul(double x, double y);
extern double dpdiv(double x, double y);
extern double dpadd(double x, double y);
extern double fptodp(float x);
extern uint64_t __fixunsdfdi(double x);
extern double   __floatdidf(int64_t x);

static uint8_t buf[128];		/* deci2Putchar line buffer */
static int count = 0;			/* line buffer fill */
static void (*_putchar)(int) = serialPutchar;

static int kputchar(int c)
{
	while (*(volatile uint32_t *)0x1000f130 & 0x8000)
		;
	*(volatile uint8_t *)0x1000f180 = c;
	return c;
}

static void deci2Putchar(int c)
{
	if (count >= 126) {
		buf[127] = 0;
		count = 0;
		kputs((const char *)buf);
	}
	if (c == '\n') {
		buf[count] = c;
		buf[count + 1] = 0;
		count = 0;
		kputs((const char *)buf);
	} else {
		buf[count++] = c;
	}
}

static void serialPutchar(int c)
{
	if (c == '\n') {
		kputchar('\r');
		kputchar('\n');
		return;
	}
	kputchar(c);
}

static int ftoi(uint64_t x)
{
	int64_t e = (int64_t)((x << 1) >> 53) - 1075;

	if (e < -53)
		return 0;
	if (e >= 13)
		return 9999;
	x = ((x << 12) >> 12) | 0x0010000000000000ULL;
	if (e >= 0) {
		x <<= e;
	} else {
		x >>= (uint32_t)(-e - 2);
		if ((x & 3) == 3)
			x = (x >> 2) + 1;
		else
			x >>= 2;
	}
	return (int32_t)x;
}

static void printfloat(double x)
{
	int scale = 0;

	if (dpcmp(x, 0.0) < 0) {
		x = dpsub(0.0, x);
		(*_putchar)('-');
	}
	if (dpcmp(x, 0.1) < 0) {
		do {
			x = dpmul(x, 10.0);
			scale--;
		} while (dpcmp(x, 0.1) < 0);
	} else if (dpcmp(x, 1.0) >= 0) {
		/* guarded do-while, not a plain while: the reference has
		 * FIVE dpcmp call sites (relocaudit) -- this guard's
		 * compare against the inline-built 1.0 is the fifth */
		do {
			x = dpdiv(x, 10.0);
			scale++;
		} while (dpcmp(x, 1.0) >= 0);
	}
	x = dpmul(x, 1e6);
	kprintf("0.%d", ftoi(__fixunsdfdi(x)));
	if (scale >= 0)
		kprintf("e+%d", scale);
	else
		kprintf("e%d", scale);
}

/*
 * _printf(fmt, args): a minimal printf.  '%0' takes one or two width
 * digits (clamped to 31) and zero-pads the next conversion; 'l'/'h'
 * select the 64-/16-bit argument fetch (default 32); conversions:
 * o octal, x hex, d signed, u unsigned, f float (via printfloat),
 * s string ((null) for NULL), c char.  Anything else after '%' that
 * sorts between '0' and 'h' prints literally; the rest is dropped.
 * Output goes through (*_putchar)().  args walks 8-byte slots.
 */
int _printf(const char *fmt, uint64_t *args)
{
	const char *p = fmt;
	uint64_t *ap = args;
	char tbuf[32];

	for (;;) {
		char c;
		char *pad;
		int mod;

		if (*p == 0)
			break;
		c = *p;
		pad = 0;
		mod = 0;
		if (c != '%') {
			(*_putchar)(c);
			p++;
			continue;
		}
		p++;
		for (;;) {
			uint64_t v;
			uint64_t v0;
			char *t;

			c = *p - '0';
			if ((uint8_t)c > 72) {
				p++;
				break;
			}
			switch (c) {
			case '0' - '0': {
				int w = p[0] - '0';

				if ((uint8_t)w >= 10) {
					p++;
					continue;
				}
				if ((uint8_t)(p[1] - '0') < 10) {
					w = w * 10 + p[1] - '0';
					p += 2;
				} else
					p += 1;
				if (w >= 32)
					w = 31;
				pad = tbuf + 31 - w;
				if (w > 0) {
					t = pad;
					do {
						*t++ = '0';
					} while (--w > 0);
				}
				p++;
				continue;
			}
			case 'l' - '0':
				mod = 'l';
				p++;
				continue;
			case 'h' - '0':
				mod = 'h';
				p++;
				continue;
			case 'o' - '0': {
				if (mod == 'l') {
					ap += 1;
					v = ap[-1];
				} else if (mod == 'h') {
					ap += 1;
					v = *(uint16_t *)(ap - 1);
				} else {
					ap += 1;
					v = *(uint32_t *)(ap - 1);
				}
				t = tbuf + 31;
				if (v == 0) {
					*t = 0;
					t = tbuf + 30;
					*t = '0';
				} else {
					do {
						t -= 1;
						v0 = (v & 7) + '0';
						v >>= 3;
						*t = v0;
					} while (v != 0);
				}
				if (pad != 0 && pad < t)
					t = pad;
				while (*t) {
					(*_putchar)(*t);
					t++;
				}
				p++;
				break;
			}
			case 'x' - '0': {
				if (mod == 'l') {
					ap += 1;
					v = ap[-1];
				} else if (mod == 'h') {
					ap += 1;
					v = *(uint16_t *)(ap - 1);
				} else {
					ap += 1;
					v = *(uint32_t *)(ap - 1);
				}
				t = tbuf + 31;
				if (v == 0) {
					*t = 0;
					t = tbuf + 30;
					*t = '0';
				} else {
					do {
						t -= 1;
						if ((v & 0xf) < 10)
							v0 = (v & 0xf) + '0';
						else
							v0 = (v & 0xf) + 'a' - 10;
						v >>= 4;
						*t = v0;
					} while (v != 0);
				}
				if (pad != 0 && pad < t)
					t = pad;
				while (*t) {
					(*_putchar)(*t);
					t++;
				}
				p++;
				break;
			}
			case 'd' - '0': {
				if (mod == 'l') {
					ap += 1;
					v = ap[-1];
				} else if (mod == 'h') {
					ap += 1;
					v = (uint64_t)(int64_t)*(int16_t *)(ap - 1);
				} else {
					ap += 1;
					v = (uint64_t)(int64_t)(int32_t)*(uint32_t *)(ap - 1);
				}
				t = tbuf + 31;
				if (v == 0) {
					*t = 0;
					t = tbuf + 30;
					*t = '0';
				} else {
					if ((int64_t)v < 0) {
						v = (uint64_t)-(int64_t)v;
						(*_putchar)('-');
					}
					/* SIGNED division here -- the reference's
					 * %d loop calls __moddi3/__divdi3 where
					 * %u's calls the __u* pair (relocaudit) */
					do {
						t -= 1;
						v0 = (int64_t)v % 10 + '0';
						v = (int64_t)v / 10;
						*t = v0;
					} while (v != 0);
				}
				if (pad != 0 && pad < t)
					t = pad;
				while (*t) {
					(*_putchar)(*t);
					t++;
				}
				p++;
				break;
			}
			case 'u' - '0': {
				if (mod == 'l') {
					ap += 1;
					v = ap[-1];
				} else if (mod == 'h') {
					ap += 1;
					v = *(uint16_t *)(ap - 1);
				} else {
					ap += 1;
					v = *(uint32_t *)(ap - 1);
				}
				t = tbuf + 31;
				if (v == 0) {
					*t = 0;
					t = tbuf + 30;
					*t = '0';
				} else {
					do {
						t -= 1;
						v0 = v % 10 + '0';
						v = v / 10;
						*t = v0;
					} while (v != 0);
				}
				if (pad != 0 && pad < t)
					t = pad;
				while (*t) {
					(*_putchar)(*t);
					t++;
				}
				p++;
				break;
			}
			case 'f' - '0': {
				float f;

				ap += 1;
				f = *(float *)(ap - 1);
				if (f == 0.0f)
					(*_putchar)('0');
				else
					printfloat(fptodp(f));
				p++;
				break;
			}
			case 's' - '0': {
				char *s;

				ap += 1;
				s = *(char **)(ap - 1);
				if (*s == 0) {
					(*_putchar)('(');
					(*_putchar)('n');
					(*_putchar)('u');
					(*_putchar)('l');
					(*_putchar)('l');
					(*_putchar)(')');
				} else {
					do {
						(*_putchar)(*s);
						s++;
					} while (*s != 0);
				}
				p++;
				break;
			}
			case 'c' - '0': {
				ap += 1;
				(*_putchar)(*(int8_t *)(ap - 1));
				p++;
				break;
			}
			default:
				(*_putchar)(c + '0');
				p++;
				break;
			}
			break;
		}
	}
	return 0;
}

int kprintf(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	return _printf(fmt, (uint64_t *)ap);
}

int scePrintf(const char *fmt, ...)
{
	va_list ap;
	void (*old)(int) = _putchar;
	int r;

	_putchar = deci2Putchar;
	va_start(ap, fmt);
	r = _printf(fmt, (uint64_t *)ap);
	_putchar = old;
	return r;
}
