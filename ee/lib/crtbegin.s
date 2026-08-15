/* freesce crtbegin.s -- constructor/destructor list head, .fini fragment,
 * __main, and ABI compat stubs.
 *
 * gcc 2.9 on this target does not emit .ctors/.dtors entries for
 * file-scope C++ objects: it emits _GLOBAL_$Ixxx (init) and
 * _GLOBAL_$Dxxx (destroy) functions and relies on collect2, which
 * does nothing here.  freesce's tools/ctorgen collects those symbols
 * into .ctors/.dtors entries, and this __main runs the constructors
 * once, from main()'s entry, in reverse link order.  The .fini
 * fragment runs the destructors at exit() time via the
 * atexit-registered _fini.
 *
 * The list symbols carry freesce-specific names on purpose: libgcc2
 * defines its own dead __CTOR_LIST__ array, and sharing the name would
 * collide.
 *
 * The 2.9 ee-gas does NOT fill branch delay slots, so this file is
 * .set noreorder throughout and every delay slot is written out
 * explicitly -- including the function epilogues, where the stack
 * restore must be the jr's delay-slot instruction.
 */
	.set	noreorder

	.section .ctors,"aw"
	.align	2
	.globl	__freesce_ctor_list__
	.type	__freesce_ctor_list__, @object
__freesce_ctor_list__:
	.word	-1

	.section .dtors,"aw"
	.align	2
	.globl	__freesce_dtor_list__
	.type	__freesce_dtor_list__, @object
__freesce_dtor_list__:
	.word	-1

	.section .init,"ax"
	.align	2
	/* no fragment needed: constructors run from __main */

	.section .fini,"ax"
	.align	2
	jal	__freesce_run_dtors
	nop

	.text
	.align	2
	.globl	__main
	.type	__main, @function
	.ent	__main
__main:
	daddiu	$sp, $sp, -24
	sd	$31, 0($sp)
	sd	$16, 8($sp)
	sd	$17, 16($sp)
	/* one-shot guard */
	lui	$16, %hi(__freesce_ctors_done)
	addiu	$16, $16, %lo(__freesce_ctors_done)
	lw	$2, 0($16)
	bnez	$2, 2f
	nop
	li	$2, 1
	sw	$2, 0($16)
	/* count entries from list+4 to the 0 terminator; $16 (s0) tracks the
	 * last entry seen -- the walk state lives in callee-saved registers
	 * because the constructors clobber $a0..$a7 */
	lui	$4, %hi(__freesce_ctor_list__)
	addiu	$4, $4, %lo(__freesce_ctor_list__)
	move	$16, $4
	move	$5, $0
1:	addiu	$4, $4, 4
	lw	$2, 0($4)
	beqz	$2, 3f
	nop
	addiu	$16, $16, 4
	addiu	$5, $5, 1
	j	1b
	nop
	/* run in reverse link order; count in $17 (s1) */
3:	beqz	$5, 2f
	nop
	move	$17, $5
4:	lw	$8, 0($16)
	addiu	$16, $16, -4
	jalr	$8
	addiu	$17, $17, -1
	bnez	$17, 4b
	nop
2:	ld	$17, 16($sp)
	ld	$16, 8($sp)
	ld	$31, 0($sp)
	jr	$31
	daddiu	$sp, $sp, 24
	.end	__main

	.align	2
	.globl	__freesce_run_dtors
	.type	__freesce_run_dtors, @function
	.ent	__freesce_run_dtors
__freesce_run_dtors:
	daddiu	$sp, $sp, -16
	sd	$31, 0($sp)
	sd	$16, 8($sp)
	/* walk pointer in $16 (s0): the destructors clobber $a0..$a7 */
	lui	$16, %hi(__freesce_dtor_list__)
	addiu	$16, $16, %lo(__freesce_dtor_list__)
1:	addiu	$16, $16, 4
	lw	$8, 0($16)
	beqz	$8, 2f
	nop
	jalr	$8
	nop
	j	1b
	nop
2:	ld	$16, 8($sp)
	ld	$31, 0($sp)
	jr	$31
	daddiu	$sp, $sp, 16
	.end	__freesce_run_dtors

/* ABI compat stubs: no frame registration or Java classes in 2.9 code */
	.align	2
	.globl	frame_dummy
	.type	frame_dummy, @function
	.ent	frame_dummy
frame_dummy:
	jr	$31
	nop
	.end	frame_dummy

	.align	2
	.globl	_Jv_RegisterClasses
	.type	_Jv_RegisterClasses, @function
	.ent	_Jv_RegisterClasses
_Jv_RegisterClasses:
	jr	$31
	nop
	.end	_Jv_RegisterClasses

	.bss
	.align	2
__freesce_ctors_done:
	.space	4

	.data
	.align	2
	.globl	__dso_handle
	.type	__dso_handle, @object
__dso_handle:
	.word	0
