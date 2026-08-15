/*
 * ERX export table, matching libpad_entry.o in the original libpad.a.
 * Layout as libdma_entry.s -- see the comment there.
 *
 * The original table omits scePadGetFrameCount even though the library
 * exports it; the omission is reproduced for parity.
 */

	.file	1 "libpad_entry.s"

	.section .rodata
libpad_libname:
	.asciiz	"libpad"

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
	.globl	_scePad_entry
	.type	_scePad_entry,@object
_scePad_entry:
	.ascii	"eRxLiB\0"
	.byte	0x41
	.word	0, 0
	.word	libpad_libname
	.byte	2, 1, 0, 0		/* version 2.1 */
	.word	0, 0

	/* reserved */
	.word	_retonly
	.word	_retonly
	.word	_retonly
	.word	_retonly

	.word	scePadInit
	.word	scePadPortOpen
	.word	scePadRead
	.word	scePadInfoAct
	.word	scePadInfoComb
	.word	scePadInfoMode
	.word	scePadSetActDirect
	.word	scePadSetActAlign
	.word	scePadGetState
	.word	scePadGetReqState
	.word	scePadSetMainMode
	.word	scePadInfoPressMode
	.word	scePadEnterPressMode
	.word	scePadExitPressMode
	.word	scePadReqIntToStr
	.word	scePadStateIntToStr
	.word	scePadEnd
	.word	scePadPortClose
	.word	scePadGetSlotMax
	.word	scePadSetWarningLevel
	.word	scePadSetDmaCallback
	.word	scePadSetFlushRate

	/* reserved */
	.word	_retonly
	.word	_retonly

	.word	-1
