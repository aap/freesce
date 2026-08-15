/*
 * ERX export table, matching libdma_entry.o in the original libdma.a.
 *
 * .erx.lib holds a fixed-layout descriptor the ERX loader reads to bind a
 * relocatable module against this library:
 *
 *   +0x00  "eRxLiB\0" magic, then 'A'
 *   +0x08  reserved
 *   +0x10  pointer to the library name
 *   +0x14  version, major then minor
 *   +0x18  reserved
 *   +0x20  entry table, one word per export, terminated by -1
 *
 * The first four entry slots are reserved and point at a stub that just
 * returns.  The order of the rest is the library's export ordinal order --
 * it is neither alphabetical nor source order, so it is reproduced exactly as
 * the original object has it.  Anything loading libdma as an ERX module
 * depends on these positions.
 *
 * If your gas dislikes the .section syntax below, the old MIPS form is
 * ".section .erx.lib" on its own.
 */

	.file	1 "libdma_entry.s"

	.section .rodata
libdma_libname:
	.asciiz	"libdma"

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
	.globl	_sceDma_entry
	.type	_sceDma_entry,@object
_sceDma_entry:
	.ascii	"eRxLiB\0"
	.byte	0x41
	.word	0, 0
	.word	libdma_libname
	.byte	1, 1, 0, 0		/* version 1.1 */
	.word	0, 0

	/* reserved */
	.word	_retonly
	.word	_retonly
	.word	_retonly
	.word	_retonly

	.word	sceDmaGetNextTag
	.word	sceDmaAddExpress
	.word	sceDmaAddRef
	.word	sceDmaAddRefe
	.word	sceDmaAddRefs
	.word	sceDmaAddCont
	.word	sceDmaGetChan
	.word	sceDmaAddNext
	.word	sceDmaReset
	.word	sceDmaAddCall
	.word	sceDmaAddRet
	.word	sceDmaAddEnd
	.word	sceDmaAddDest
	.word	sceDmaAddDests
	.word	sceDmaPutEnv
	.word	sceDmaAddIRef
	.word	sceDmaAddIRefe
	.word	sceDmaAddIRefs
	.word	sceDmaAddICont
	.word	sceDmaAddINext
	.word	sceDmaAddICall
	.word	sceDmaAddIRet
	.word	sceDmaAddIEnd
	.word	sceDmaAddIDest
	.word	sceDmaAddIDests
	.word	sceDmaGetEnv
	.word	sceDmaPutStallAddr
	.word	sceDmaSend
	.word	sceDmaSendN
	.word	sceDmaSendI
	.word	sceDmaRecv
	.word	sceDmaRecvN
	.word	sceDmaRecvI
	.word	sceDmaSync
	.word	sceDmaWatch
	.word	sceDmaPause
	.word	sceDmaRestart

	.word	-1
