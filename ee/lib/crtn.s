/* freesce crtn.s -- _init/_fini function epilogues.
 *
 * The 2.9 ee-gas does NOT fill branch delay slots (the compiler
 * schedules them itself), so hand-written epilogues need .set
 * noreorder: the stack restore must sit in the jr's delay slot or it
 * is never executed.
 */
	.set	noreorder

	.section .init,"ax"
	.align	2
	ld	$31, 40($sp)
	jr	$31
	daddiu	$sp, $sp, 48

	.section .fini,"ax"
	.align	2
	ld	$31, 40($sp)
	jr	$31
	daddiu	$sp, $sp, 48
