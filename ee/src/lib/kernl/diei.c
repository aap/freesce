/* diei.o -- DIntr/EIntr: disable/enable interrupts, reporting whether
 * they had been enabled.  NEW member at 2.4: no 1.0/2.0 counterpart
 * exists (freesce shipped these two functions early, as convenience
 * members DIntr.c/EIntr.c, because the 2.0-vintage members already
 * call them; this file absorbs both now that the real member exists to
 * reverse).  2.4's diei.o is byte-identical to the 2.4.2 disc's
 * (DTL-S2324); 3.0.3's differs ONLY by two extra nops in DIntr's spin
 * loop -- see below, that delta is a compiler fingerprint, not source.
 *
 * DIntr loops: `di' does not take effect until the pipeline has
 * drained, so it re-reads Status.EIE after a sync.p and retries until
 * the bit is actually clear.  Without that a caller can return from
 * DIntr with interrupts still live.  EIntr samples EIE, executes `ei',
 * and reports whether interrupts had already been on.
 *
 * Parity notes (the deepest source-shape hunt in libkernl so far):
 *
 *  - EIntr is byte-EXACT.  DIntr is structural: 19 instructions built
 *    vs the reference's 18, with two residuals that survived ~25
 *    source spellings x 4 compiler builds (990721, two genuine
 *    991111-01 binaries incl. the 2.4.2 disc's own, 2.96-ee) x flag
 *    sweeps: (1) the entry mfc0/lui/and triple allocates status->v0/
 *    mask->v1 where the reference has v1/v0, and (2) the ret=0 arm's
 *    duplicated return carries its value copy before the jr instead of
 *    in its delay slot.  Both are register-allocation/reorg texture of
 *    the same class accepted elsewhere in this tree.
 *
 *  - The spin loop must be a GOTO loop in source: gcc 2.9 emits loop
 *    notes only for statement loops, and with them comes invariant
 *    hoisting that pulls the mask's lui out of the loop -- the
 *    reference reloads `lui 0x1' INSIDE the loop, every iteration, and
 *    keeps a nop before the (8-aligned) loop head, hence the explicit
 *    .p2align 3.  Splitting di/sync.p into two asm statements keeps
 *    the loop's RTL insn count high enough that 991111's new
 *    R5900-erratum padder (mips_r5900_lengthen_loops, absent from
 *    990721 -- confirmed from the ee-gcc source diff between the two
 *    branches) inserts no nops, matching the unpadded 2.4 reference.
 *    3.0.3's diei.o is this same code WITH two padder nops before the
 *    loop branch: same source, recompiled by a padder-era compiler --
 *    the cleanest same-source/two-compilers pair in the archive so
 *    far.
 */
#include "libkernl.h"
#include "eekernel.h"

#ifdef FREESCE_SKY_STUBS

int
DIntr(void)
{
	/* Interrupts are never enabled on the simulator -- see EnableInt.c
	 * for why crt0 does not `ei' there -- so report "was disabled" and
	 * leave the callers' EIntr a no-op too. */
	return 0;
}

int
EIntr(void)
{
	/* `ei' on SKY raises a spurious interrupt that lands in the fake
	 * monitor ROM -- see EnableInt.c. */
	return 0;
}

#else

int
DIntr(void)
{
	int stat, ret;

	stat = _fs_eie();
	ret = stat != 0;
	if(stat == 0)
		goto none;
	/* R5900 short-loop erratum: keep the spin loop's head 8-aligned.
	 * The loop itself must stay a goto loop -- see the header. */
	__asm__ volatile(".p2align 3");
retry:
	__asm__ volatile("di" ::: "memory");
	__asm__ volatile("sync.p" ::: "memory");
	if(_fs_eie())
		goto retry;
out:
	return ret;
none:
	ret = 0;
	goto out;
}

int
EIntr(void)
{
	int was = _fs_eie();
	__asm__ volatile("ei" ::: "memory");
	return was != 0;
}

#endif
