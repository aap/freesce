/* Minimal IOP module: the smallest input that still exercises every
 * field iopfixup has to get right -- .text, .rodata, .data, .sbss (via
 * ld -dc's common allocation), .bss, a ModuleInfo and an entry point.
 * Built and checked by `make check-irx'; needs no import library, so it
 * works on a machine with nothing but the freesce IOP toolchain.
 */

struct irx_id {
	const char *name;
	unsigned short version;
	unsigned short unused;
};

static const char modname[] = "freesce_test";
static const char msg[] = "freesce";

struct irx_id Module = { modname, 0x0101, 0 };

int tiny_small;			/* common -> .sbss under ld -dc */
static char tiny_buf[64];	/* .bss */

int
start(int argc, char *argv[])
{
	(void)argc;
	(void)argv;
	tiny_buf[0] = msg[0];
	tiny_small = 1;
	return 1;		/* NO_RESIDENT_END */
}
