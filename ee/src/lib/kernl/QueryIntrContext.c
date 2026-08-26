/* QueryIntrContext -- freesce COMPAT member, not part of SCE's 2.4.2
 * libkernl.a.  The function is a 2.5-era addition to intr.o (absent
 * from the genuine 2.4.2 reference this tree targets), but the
 * 3.2-ee toolchain's libstdc++ (gthr-default.h) links against it, so
 * a 2.4-vintage libkernl that can't satisfy it would break every C++
 * program built with the later compilers.  Shipped as its own tiny
 * member, clearly outside the reference archive's member set -- the
 * same convenience-member precedent as the pre-2.4 DIntr.c/EIntr.c.
 * Body identical to the 2.5 intr.o version (git history, c9fea2c^),
 * which is byte-exact against that reference.
 *
 * Returns nonzero when called from interrupt context (Status.IE
 * clear -- interrupts disabled means we are inside a handler). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int QueryIntrContext(void) { return 0; }

#else

int
QueryIntrContext(void)
{
	int status;

	__asm__ volatile("mfc0 %0, $12" : "=r"(status));
	return (status ^ 1) & 1;
}

#endif
