/* freesce crt0.s -- EE C/C++ runtime entry.
 *
 * Free reimplementation of EE program startup.  The instruction stream
 * is written to be byte-identical to what the standard SDK assembles
 * for this contract: clear all GPRs/FPRs and the special accumulators,
 * zero .bss (byte-align head, SQ the middle, byte tail), ask the kernel
 * for the main-thread stack (InitMainThread, syscall 60), set the heap
 * (InitHeap, syscall 61), run _InitSys, FlushCache(0), run the weak
 * _init chain, register the weak _fini chain with atexit(), enable
 * interrupts and call main(argc, argv); main's return value goes to
 * exit().
 *
 * The spare nops inside the bss-clear loops are intentional: they keep
 * the instruction addresses of the older (pre-bss-fix) startup code
 * stable, which the original startup file does for compatibility with
 * previously built binaries.
 *
 * FREESCE_SKY builds a simulator flavour: the kernel syscalls become
 * calls into libkernl (the SKY simulator has no kernel, so InitMainThread
 * etc. are provided as stubs there) and `ei' goes through
 * _freesce_EnableInt (a no-op on SKY -- the sim has a pending interrupt
 * event that fires the moment IE is set and lands in the fake monitor
 * ROM).  Without FREESCE_SKY the object is the hardware/SCE contract,
 * syscalls and `ei' included.
 */

#define ARG_SIZ (256 + 16*4 + 1*4)

	.text
	.align	2
	.globl	_init
	.type	_init, @function
	.weak	_init
	.globl	_fini
	.type	_fini, @function
	.weak	_fini

	.set	noat
	.set	noreorder

	.globl	ENTRYPOINT
	.globl	_start
	.ent	_start

	nop
	nop
ENTRYPOINT:
_start:
/* clear GPRs (k0/k1 are kernel-reserved and left alone) */
	padduw	$1, $0, $0
	padduw	$2, $0, $0
	padduw	$3, $0, $0
	padduw	$4, $0, $0
	padduw	$5, $0, $0
	padduw	$6, $0, $0
	padduw	$7, $0, $0
	padduw	$8, $0, $0
	padduw	$9, $0, $0
	padduw	$10, $0, $0
	padduw	$11, $0, $0
	padduw	$12, $0, $0
	padduw	$13, $0, $0
	padduw	$14, $0, $0
	padduw	$15, $0, $0
	padduw	$16, $0, $0
	padduw	$17, $0, $0
	padduw	$18, $0, $0
	padduw	$19, $0, $0
	padduw	$20, $0, $0
	padduw	$21, $0, $0
	padduw	$22, $0, $0
	padduw	$23, $0, $0
	padduw	$24, $0, $0
	padduw	$25, $0, $0

	padduw	$28, $0, $0
	padduw	$29, $0, $0
	padduw	$30, $0, $0
	padduw	$31, $0, $0

/* clear HI/LO and the multiply-accumulate helpers */
	mthi	$0
	mthi1	$0
	mtlo	$0
	mtlo1	$0
	mtsah	$0, 0

/* clear the FP registers and FCCR */
	mtc1	$0, $f0
	mtc1	$0, $f1
	mtc1	$0, $f2
	mtc1	$0, $f3
	mtc1	$0, $f4
	mtc1	$0, $f5
	mtc1	$0, $f6
	mtc1	$0, $f7
	mtc1	$0, $f8
	mtc1	$0, $f9
	mtc1	$0, $f10
	mtc1	$0, $f11
	mtc1	$0, $f12
	mtc1	$0, $f13
	mtc1	$0, $f14
	mtc1	$0, $f15
	mtc1	$0, $f16
	mtc1	$0, $f17
	mtc1	$0, $f18
	mtc1	$0, $f19
	mtc1	$0, $f20
	mtc1	$0, $f21
	mtc1	$0, $f22
	mtc1	$0, $f23
	mtc1	$0, $f24
	mtc1	$0, $f25
	mtc1	$0, $f26
	mtc1	$0, $f27
	mtc1	$0, $f28
	mtc1	$0, $f29
	mtc1	$0, $f30
	mtc1	$0, $f31
	adda.s	$f0, $f1
	sync.p
	ctc1	$0, $31

/* zero .bss [_fbss, _end): byte-align the head, SQ the middle,
 * byte tail.  $2 walks the range, $3 holds _end. */
zerobss:
	lui	$2, %hi(_fbss)
	lui	$3, %hi(_end)
	addiu	$2, $2, %lo(_fbss)
	addiu	$3, $3, %lo(_end)
	#
1:	andi	$4, $2, 0x000f
	beqz	$4, 2f
	nop
	sb	$0, ($2)
	addiu	$2, $2, 0x1
	nop
	j	1b
	nop
	#
2:	lui	$4, 0xffff
	ori	$4, $4, 0xfff0
	and	$4, $3, $4		/* $4 = _end & ~15 */
3:	beq	$2, $4, 4f
	nop
	sq	$0, ($2)
	addiu	$2, $2, 16
	nop
	nop
	j	3b
	nop
	#
4:	beq	$2, $3, 5f
	nop
	sb	$0, ($2)
	addiu	$2, $2, 0x1
	nop
	nop
	j	4b
	nop
5:

/* initialize the main thread: InitMainThread(gp, _stack, _stack_size,
 * _args, _root) -> sp */
	lui	$4, %hi(_gp)
	lui	$5, %hi(_stack)
	lui	$6, %hi(_stack_size)
	lui	$7, %hi(_args)
	lui	$8, %hi(_root)
	addiu	$4, $4, %lo(_gp)
	addiu	$5, $5, %lo(_stack)
	addiu	$6, $6, %lo(_stack_size)
	addiu	$7, $7, %lo(_args)
	addiu	$8, $8, %lo(_root)
	move	$28, $4
#ifdef FREESCE_SKY
	jal	InitMainThread
	nop
#else
	addiu	$3, $0, 60		/* InitMainThread */
	syscall
#endif
	move	$29, $2

/* initialize the heap area: InitHeap(_end, _heap_size) */
	lui	$4, %hi(_end)
	lui	$5, %hi(_heap_size)
	addiu	$4, $4, %lo(_end)
	addiu	$5, $5, %lo(_heap_size)
#ifdef FREESCE_SKY
	jal	InitHeap
	nop
#else
	addiu	$3, $0, 61		/* InitHeap */
	syscall
#endif

/* initialize the kernel/library environment */
	jal	_InitSys
	nop

/* flush the data cache */
	jal	FlushCache
	move	$4, $0

/* run the .init chain (global constructors) if there is one */
	lui	$16, %hi(_init)
	addiu	$16, $16, %lo(_init)
	beqz	$16, 8f
	nop
	jalr	$16
	nop
8:
/* register the .fini chain with atexit() if there is one */
	lui	$4, %hi(_fini)
	addiu	$4, $4, %lo(_fini)
	beqz	$4, 9f
	nop
	jal	atexit
	nop
9:
/* enable interrupts, then call main(argc, argv) */
#ifdef FREESCE_SKY
	jal	_freesce_EnableInt
	nop
#else
	ei
#endif
	lui	$2, %hi(_args)
	addiu	$2, $2, %lo(_args)
	lw	$4, ($2)
	jal	main
	addiu	$5, $2, 4

/* main's return value goes to exit() */
	j	exit
	move	$4, $2
	.end	_start

/* _exit(status): process exit through the kernel */
	.align	3
	.globl	_exit
	.ent	_exit
_exit:
	j	Exit
	nop
	.end	_exit

/* _root(): the default thread root -- exits the current thread */
	.align	3
	.ent	_root
_root:
#ifdef FREESCE_SKY
	j	ExitThread
	nop
#else
	addiu	$3, $0, 35		/* ExitThread */
	syscall
#endif
	.end	_root

/* _args: argc, argv and spare; the loader/kernel fills this in */
	.bss
	.align	6
_args:	.space	ARG_SIZ
