/*
 * libpc - reverse engineered from scelibs/libpc.o ("PsIIlibpc   3000").
 *
 * Both functions are single inline assembly blocks in the original: di, eret,
 * mtps/mtpc and mtc0 to ErrorEPC have no C spelling, and the or/xor idiom
 * used to clear a bit is not something gcc emits.
 *
 * The blocks read the incoming arguments straight out of $4/$5/$6 and clobber
 * $2/$3/$7 without telling gcc.  That only works because these are leaf
 * functions whose bodies are nothing but the asm, which is how the original
 * was built.  Don't add C code around them.
 *
 * .set noreorder is used so the delay slots and the hazard padding are exactly
 * what the original object has, rather than whatever gas decides to insert.
 */

#include <libpc.h>

/*
 * The ERX library-info tag.  Nothing references it, so a compiler newer than
 * the SDK's drops it unless told to keep it -- and it has to stay, because it
 * is what identifies the module.
 */
#if defined(__GNUC__) && __GNUC__ >= 4
__attribute__((used))
#endif
static char __ps2_libinfo__[16] = "PsIIlibpc   3000";

/*
 * PCR0/PCR1 are only writable with Status.ERL set, so this raises the error
 * level, writes the three registers, and drops back out via eret to
 * ErrorEPC = ra -- which returns straight to the caller, skipping the
 * compiler's own epilogue below.
 *
 * Interrupts are disabled first if they were enabled, and the EIE state is
 * folded back into Status before the counters are touched.
 */
void
scePcStart(int control, int counter0, int counter1)
{
	__asm__ __volatile__ (
	"	.set	push			\n"
	"	.set	noreorder		\n"
	"	mfc0	$3, $12			\n"	/* v1 = Status        */
	"	lui	$2, 0x1			\n"
	"	and	$3, $3, $2		\n"	/* v1 = Status & EIE  */
	"	beqz	$3, 2f			\n"	/* already disabled?  */
	"	 lui	$7, 0x1			\n"
	"	nop				\n"
	"1:	di				\n"
	"	sync.p				\n"
	"	mfc0	$2, $12			\n"
	"	and	$2, $2, $7		\n"
	"	nop				\n"
	"	nop				\n"
	"	nop				\n"
	"	bnez	$2, 1b			\n"	/* until EIE is clear */
	"	 nop				\n"
	"2:	mfc0	$2, $12			\n"
	"	sync.p				\n"
	"	ori	$2, $2, 0x6		\n"	/* set ERL and EXL    */
	"	xori	$2, $2, 0x2		\n"	/* clear EXL, keep ERL*/
	"	or	$2, $2, $3		\n"	/* restore saved EIE  */
	"	mtc0	$2, $12			\n"
	"	sync.p				\n"
	"	mtps	$4, 0			\n"	/* PCCR = control     */
	"	mtpc	$5, 0			\n"	/* PCR0 = counter0    */
	"	mtpc	$6, 1			\n"	/* PCR1 = counter1    */
	"	mtc0	$31, $30		\n"	/* ErrorEPC = ra      */
	"	sync.p				\n"
	"	eret				\n"
	"	.set	pop			\n"
	);
}

/*
 * Only PCCR is touched here, and that one is writable without raising the
 * error level, so no eret dance is needed.
 */
void
scePcStop(void)
{
	__asm__ __volatile__ (
	"	.set	push			\n"
	"	.set	noreorder		\n"
	"	mfps	$3, 0			\n"	/* v1 = PCCR          */
	"	lui	$2, 0x8000		\n"
	"	or	$3, $3, $2		\n"
	"	xor	$3, $3, $2		\n"	/* clear CTE          */
	"	mtps	$3, 0			\n"
	"	.set	pop			\n"
	);
}
