/*
 * ERX export table, matching libgraph_entry.o in the original libgraph.a.
 *
 * Layout as libdma_entry.s -- see the comment there.  The entry order is the
 * library's export ordinal order; anything loading libgraph as an ERX module
 * depends on these positions, so do not tidy it.
 *
 * Note sceGszbufaddr is not in the table even though it is a global symbol,
 * and neither is sceGsGetErxEntries itself.
 */

	.file	1 "libgraph_entry.s"

	.section .rodata
libgraph_libname:
	.asciiz	"libgraph"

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
	.globl	_sceGraph_entry
	.type	_sceGraph_entry,@object
_sceGraph_entry:
	.ascii	"eRxLiB\0"
	.byte	0x41
	.word	0, 0
	.word	libgraph_libname
	.byte	1, 1, 0, 0		/* version 1.1 */
	.word	0, 0

	/* reserved */
	.word	_retonly
	.word	_retonly
	.word	_retonly
	.word	_retonly

	.word	sceGsResetGraph
	.word	sceGsGetGParam
	.word	sceGsResetPath
	.word	sceGsSetDefDispEnv
	.word	sceGsPutDispEnv
	.word	sceGsSetDefDrawEnv
	.word	sceGsPutDrawEnv
	.word	sceGsSetDefDBuff
	.word	sceGsSwapDBuff
	.word	sceGsSyncV
	.word	sceGsSyncPath
	.word	sceGsSetDefTexEnv
	.word	sceGsSetDefAlphaEnv
	.word	sceGsSetDefClear
	.word	sceGsSetDefLoadImage
	.word	sceGsSetDefStoreImage
	.word	sceGsExecLoadImage
	.word	sceGsExecStoreImage
	.word	sceGsSyncVCallback
	.word	sceGsPutIMR
	.word	sceGsGetIMR
	.word	isceGsPutIMR
	.word	isceGsGetIMR
	.word	sceGsSetHalfOffset
	.word	sceGsSetDefDrawEnv2
	.word	sceGsSetDefClear2
	.word	sceGsSetDefTexEnv2
	.word	sceGsSetDefAlphaEnv2
	.word	sceGsSetHalfOffset2
	.word	sceGsSetDefDBuffDc
	.word	sceGsSwapDBuffDc

	.word	-1
