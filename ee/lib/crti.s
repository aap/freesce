/* freesce crti.s -- _init/_fini function prologues.
 *
 * Together with crtn.s these bracket the .init/.fini chains: the
 * fragments contributed by crtbegin.s (and any object) land between
 * this prologue and crtn's epilogue.  64-bit saves, matching the
 * mips3-register ABI of the 2.9 toolchain.
 */
	.section .init,"ax"
	.align	2
	.globl	_init
	.type	_init, @function
_init:
	daddiu	$sp, $sp, -48
	sd	$31, 40($sp)

	.section .fini,"ax"
	.align	2
	.globl	_fini
	.type	_fini, @function
_fini:
	daddiu	$sp, $sp, -48
	sd	$31, 40($sp)
