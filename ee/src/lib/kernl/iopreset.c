/* iopreset.c -- IOP reset/reboot family.  NEW at 2.0: none of these
 * four names exist in 1.0's libkernl.a at all (confirmed: absent from
 * its symbol table -- this is a rewrite of eestub.o's IOP-facing half
 * the plan long anticipated, not a rename of anything).
 *
 * sceSifResetIop is the real primitive: it builds a 104-byte SIF-DMA
 * "reset packet" (opcode 0x80000003) carrying an optional argument
 * string and a mode word, transmits it directly to the IOP's
 * registered receive address via sceSifSetDma (bypassing the higher-
 * level sceSifSendCmd path entirely -- confirmed from the object: zero
 * relocations to sceSifSendCmd), then clears the SIF handshake
 * registers so a fresh sceSifInitCmd()/sceSifInitRpc() can renegotiate
 * once the IOP comes back up.  sceSifRebootIop is a thin convenience
 * wrapper over it: it always boots the fixed BIOS loader stub
 * "rom0:UDNL " (note the trailing space, baked into the literal as
 * the argument separator -- confirmed from .rodata) and passes the
 * caller's own `img` straight through as UDNL's own argument, printing
 * a diagnostic and refusing anything that would overflow its 80-byte
 * local buffer instead of truncating silently.  sceSifIsAliveIop and
 * sceSifSyncIop are both one-shot bit tests against the same SIF_SMFLG
 * register other kernel members already poll (sifcmd.c's own
 * handshake, tty.o's verified-disable bracket) -- bits 0x10000 and
 * 0x40000 respectively, confirmed from the object (both need a `lui'
 * to materialize, easy to misread as the small integers 1/4 instead
 * of the shifted bit patterns they actually are), not adjacent or
 * otherwise related bits.
 *
 * 2.4 diff-forward (PARTIAL -- see LIBKERNL-PLAN.md): sceSifResetIop
 * gains one new call, `sceSifSetReg(SIF_SMFLG, 0x40000)` right after
 * the reset packet's sceSifWriteBackDCache and before sceSifSetDma
 * sends it -- proactively clearing the same "IOP synced" bit
 * sceSifSyncIop tests/clears, so a stale synced flag from before the
 * reset doesn't linger.  sceSifRebootIop's `printf` becomes
 * `scePrintf` (confirmed from the real object's own relocation target
 * name -- same rename kprintf.c's own family already uses elsewhere in
 * this tree).  sceSifIsAliveIop is unchanged.
 *
 * sceSifSyncIop is NOT landed: the real 2.4 object no longer clears
 * SIF_SMFLG's 0x40000 bit itself and calls a genuinely new external
 * symbol instead of sceTtyInit -- confirmed directly from the object's
 * own string table, not a typo of ours: `sceResetttyinit` (sic, triple
 * "t"). Nothing in this tree defines that name at any vintage (checked
 * tty.o's own real 2.4 object too -- it isn't there either), so this
 * is presumably a new, undocumented libkernl entry point with no
 * reference implementation available yet. Left at its 2.0 shape
 * (clear the bit here, call the old sceTtyInit) rather than guess at
 * `sceResetttyinit`'s behavior.
 */
#include <sif.h>
#include <sifcmd.h>
#include <sifdev.h>
#include <sifrpc.h>

extern int sceTtyInit(void);
extern int scePrintf(const char *fmt, ...);

/* Layout confirmed from the object's own store pattern: a 1-byte
 * `size' (always 104, this struct's own sizeof), 3 pad bytes the
 * reference clears but nothing reads, two reserved words (the second,
 * `opcode', is the only one ever given a real value: 0x80000003 --
 * unconfirmed as a named SCE constant, kept as the literal), the
 * caller's argument length, the caller's mode word, and the argument
 * string itself. */
typedef struct {
	unsigned char size;
	unsigned char pad[3];
	int           unused1;
	unsigned int  opcode;
	int           unused2;
	int           arglen;
	int           mode;
	char          arg[80];
} _ResetIopPkt;

static _ResetIopPkt rdata;

int
sceSifResetIop(const char *arg, int mode)
{
	sceSifDmaData sdd;
	unsigned int subaddr;
	int i;

	/* Passing `arg' itself here looks wrong for a function named
	 * "stop DMA", but it is exactly what the object does: $a0 is
	 * never reloaded between entry and this call.  Reproduced as
	 * observed, per this tree's standing policy. */
	sceSifStopDma((int)arg);
	subaddr = sceSifGetReg(SIF_SYSREG_SUBADDR);

	rdata.mode = mode;
	if (arg[0] != 0) {
		i = 0;
		do {
			rdata.arg[i] = arg[i];
			i++;
		} while (arg[i] != 0);
	} else {
		i = 0;
	}
	rdata.unused1 = 0;
	rdata.arglen = i;
	rdata.opcode = 0x80000003;
	rdata.size = sizeof rdata;

	sceSifWriteBackDCache(&rdata, sizeof rdata);

	sdd.addr = subaddr;
	sdd.size = sizeof rdata;
	sdd.mode = 0x44;
	sdd.data = (unsigned int)&rdata;

	sceSifSetReg(SIF_SMFLG, 0x40000);

	if (sceSifSetDma(&sdd, 1) == 0)
		return 0;

	sceSifSetReg(SIF_SMFLG, 0x10000);
	sceSifSetReg(SIF_SMFLG, 0x20000);
	sceSifSetReg(0x80000002, 0);	/* a 3rd SIF sysreg mirror, name TBD */
	sceSifSetReg(SIF_SYSREG_SUBADDR, 0);
	return 1;
}

int
sceSifIsAliveIop(void)
{
	if (sceSifGetReg(SIF_SMFLG) & 0x10000)
		return 1;
	return 0;
}

int
sceSifSyncIop(void)
{
	if (sceSifGetReg(SIF_SMFLG) & 0x40000) {
		sceSifSetReg(SIF_SMFLG, 0x40000);
		sceTtyInit();
		return 1;
	}
	return 0;
}

int
sceSifRebootIop(const char *img)
{
	static const char _udnl[] = "rom0:UDNL ";
	char buf[80];
	const char *p, *base, *s;
	char *d;
	int len;

	s = _udnl;
	base = img - 11;
	if (img[0] != 0) {
		p = img;
		do {
			p++;
		} while (*p != 0);
		len = p - base;
	} else {
		len = img - base;
	}
	if (len >= 81) {
		scePrintf("too long parameter '%s'\n", img);
		return 0;
	}

	sceSifInitRpc(0);
	sceSifExitRpc();

	d = buf;
	if (*s != 0) {
		do {
			*d++ = *s++;
		} while (*s != 0);
	}
	if (img[0] != 0) {
		p = img;
		do {
			*d++ = *p++;
		} while (*p != 0);
	}
	*d = 0;

	return sceSifResetIop(buf, 0);
}
