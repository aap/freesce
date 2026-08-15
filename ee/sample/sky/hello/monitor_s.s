/*
 * SKY simulator monitor primitives (break ABI, see mips.igen).
 *
 * The 2.9 ee-gas does not fill branch delay slots: .set noreorder and
 * explicit delay-slot instructions everywhere.
 */
	.text
	.set	noreorder

	.globl	_sky_printf
	.ent	_sky_printf
_sky_printf:			/* (const char *fmt, int arg) */
	break	0xffff2
	jr	$31
	nop
	.end	_sky_printf

	.globl	_sky_halt
	.ent	_sky_halt
_sky_halt:			/* (int status) -- does not return */
	beqz	$4, 1f
	nop
	break	0xfffff		/* non-zero status: halt 15 */
1:	break	0xffff0		/* zero: halt 0 */
	jr	$31
	nop
	.end	_sky_halt
