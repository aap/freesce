/*
 * ERX export table, matching libpc_entry.o in the original libpc.a.
 * Layout as libdma_entry.s -- see the comment there.
 *
 * Two reserved slots follow the four real entries before the terminator.
 */

	.file	1 "libpc_entry.s"

	.section .rodata
libpc_libname:
	.asciiz	"libpc"

	.text
	.align	2
_retonly:
	.set	push
	.set	noreorder
	jr	$31
	nop
	nop
	nop
	.set	pop

	.section .erx.lib,"aw",@progbits
	.align	2
	.globl	_scePc_entry
	.type	_scePc_entry,@object
_scePc_entry:
	.ascii	"eRxLiB\0"
	.byte	0x41
	.word	0, 0
	.word	libpc_libname
	.byte	1, 1, 0, 0		/* version 1.1 */
	.word	0, 0

	/* reserved */
	.word	_retonly
	.word	_retonly
	.word	_retonly
	.word	_retonly

	.word	scePcStart
	.word	scePcStop
	.word	scePcGetCounter0
	.word	scePcGetCounter1

	/* reserved */
	.word	_retonly
	.word	_retonly

	.word	-1
