/*
 * ERX export table, matching libdev_entry.o in the original libdev.a.
 * Layout as libdma_entry.s / libvu0_entry.s -- see the comment there.
 *
 * Version 0x0101; the four reserved slots point at _retonly; the 65
 * named entries follow in the SDK's order (vu0, vu1, gif, vif0,
 * vif1, devcons, devfont) with a -1 terminator.
 */

	.file	1 "libdev_entry.s"

	.section .rodata
libdev_libname:
	.asciiz	"libdev"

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
	.globl	_sceDev_entry
	.type	_sceDev_entry,@object
_sceDev_entry:
	.ascii	"eRxLiB\0"
	.byte	0x41
	.word	0, 0
	.word	libdev_libname
	.byte	1, 1, 0, 0		/* version 1.1 */
	.word	0, 0

	/* reserved */
	.word	_retonly
	.word	_retonly
	.word	_retonly
	.word	_retonly

	.word	sceDevVu0Continue
	.word	sceDevVu0Exec
	.word	sceDevVu0GetCnd
	.word	sceDevVu0GetDBit
	.word	sceDevVu0GetTBit
	.word	sceDevVu0GetTpc
	.word	sceDevVu0Pause
	.word	sceDevVu0PutCnd
	.word	sceDevVu0PutDBit
	.word	sceDevVu0PutTBit
	.word	sceDevVu0Reset
	.word	sceDevVu1Continue
	.word	sceDevVu1Exec
	.word	sceDevVu1GetCnd
	.word	sceDevVu1GetDBit
	.word	sceDevVu1GetTBit
	.word	sceDevVu1GetTpc
	.word	sceDevVu1Pause
	.word	sceDevVu1PutCnd
	.word	sceDevVu1PutDBit
	.word	sceDevVu1PutTBit
	.word	sceDevVu1Reset
	.word	sceDevGifContinue
	.word	sceDevGifGetCnd
	.word	sceDevGifGetImtMode
	.word	sceDevGifGetP3msk
	.word	sceDevGifPause
	.word	sceDevGifPutFifo
	.word	sceDevGifPutImtMode
	.word	sceDevGifPutP3msk
	.word	sceDevGifReset
	.word	sceDevVif0Continue
	.word	sceDevVif0GetCnd
	.word	sceDevVif0GetErr
	.word	sceDevVif0Pause
	.word	sceDevVif0PutErr
	.word	sceDevVif0PutFifo
	.word	sceDevVif0Reset
	.word	sceDevVif1Continue
	.word	sceDevVif1GetCnd
	.word	sceDevVif1GetErr
	.word	sceDevVif1GetFifo
	.word	sceDevVif1Pause
	.word	sceDevVif1PutErr
	.word	sceDevVif1PutFifo
	.word	sceDevVif1Reset
	.word	sceDevConsAttribute
	.word	sceDevConsClear
	.word	sceDevConsClearBox
	.word	sceDevConsClose
	.word	sceDevConsDraw
	.word	sceDevConsDrawS
	.word	sceDevConsFrame
	.word	sceDevConsGet
	.word	sceDevConsInit
	.word	sceDevConsLocate
	.word	sceDevConsMessage
	.word	sceDevConsMove
	.word	sceDevConsOpen
	.word	sceDevConsPrintf
	.word	sceDevConsPut
	.word	sceDevConsRef
	.word	sceDevConsRollup
	.word	sceDevConsSetColor
	.word	sceDevFont
	.word	-1
