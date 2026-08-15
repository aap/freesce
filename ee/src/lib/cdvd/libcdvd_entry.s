/*
 * ERX export table, matching libcdvd_entry.o in the original libcdvd.a.
 * Layout as libdma_entry.s -- see the comment there.
 *
 * The original table has 184 slots: 8 header words, 55 named entries
 * (including the four internal _sceCd* functions), _retonly stubs in the
 * gaps, and the -1 terminator.  Slot indices below are the ERX ordinals;
 * they match the ilb import list (PsIIlibcdvd 3000, E 004 .. E 160).
 */

	.file	1 "libcdvd_entry.s"

	.section .rodata
libcdvd_libname:
	.asciiz	"libcdvd"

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
	.globl	_sceCd_entry
	.type	_sceCd_entry,@object
_sceCd_entry:
	.ascii	"eRxLiB\0"
	.byte	0x41
	.word	0, 0
	.word	libcdvd_libname
	.byte	2, 1, 0, 0		/* version 2.1 */
	.word	0, 0

	/* reserved 0-3 */
	.word	_retonly
	.word	_retonly
	.word	_retonly
	.word	_retonly

	.word	sceCdInit		/* 4 */
	.word	sceCdStandby		/* 5 */
	.word	sceCdRead		/* 6 */
	.word	sceCdSeek		/* 7 */
	.word	sceCdGetError		/* 8 */
	.word	sceCdGetToc		/* 9 */
	.word	sceCdSearchFile		/* 10 */
	.word	sceCdSync		/* 11 */
	.word	sceCdGetDiskType	/* 12 */
	.word	sceCdDiskReady		/* 13 */
	.word	sceCdTrayReq		/* 14 */
	.word	sceCdStop		/* 15 */
	.word	sceCdPosToInt		/* 16 */
	.word	sceCdIntToPos		/* 17 */

	/* reserved 18-23 */
	.rept	6
	.word	_retonly
	.endr

	.word	sceCdReadClock		/* 24 */

	/* reserved 25-27 */
	.rept	3
	.word	_retonly
	.endr

	.word	sceCdStatus		/* 28 */

	/* reserved 29-36 */
	.rept	8
	.word	_retonly
	.endr

	.word	sceCdCallback		/* 37 */
	.word	sceCdPause		/* 38 */
	.word	sceCdBreak		/* 39 */
	.word	sceCdReadCDDA		/* 40 */

	/* reserved 41-43 */
	.rept	3
	.word	_retonly
	.endr

	.word	sceCdGetReadPos		/* 44 */
	.word	sceCdCtrlADout		/* 45 */

	/* reserved 46-49 */
	.rept	4
	.word	_retonly
	.endr

	.word	_sceCdSC		/* 50 */

	/* reserved 51-55 */
	.rept	5
	.word	_retonly
	.endr

	.word	sceCdStInit		/* 56 */
	.word	sceCdStRead		/* 57 */
	.word	sceCdStSeek		/* 58 */
	.word	sceCdStStart		/* 59 */
	.word	sceCdStStat		/* 60 */
	.word	sceCdStStop		/* 61 */

	/* reserved 62-63 */
	.rept	2
	.word	_retonly
	.endr

	.word	_sceCdRM		/* 64 */

	/* reserved 65 */
	.word	_retonly

	.word	sceCdReadChain		/* 66 */
	.word	sceCdStPause		/* 67 */
	.word	sceCdStResume		/* 68 */

	/* reserved 69-73 */
	.rept	5
	.word	_retonly
	.endr

	.word	sceCdPowerOff		/* 74 */
	.word	sceCdMmode		/* 75 */

	/* reserved 76 */
	.word	_retonly

	.word	sceCdStSeekF		/* 77 */
	.word	sceCdPOffCallback	/* 78 */

	/* reserved 79-82 */
	.rept	4
	.word	_retonly
	.endr

	.word	sceCdReadDvdDualInfo	/* 83 */
	.word	sceCdLayerSearchFile	/* 84 */

	/* reserved 85-130 */
	.rept	46
	.word	_retonly
	.endr

	.word	sceCdNcmdDiskReady	/* 131 */
	.word	_sceCd_ncmd_prechk	/* 132 */
	.word	_sceCd_scmd_prechk	/* 133 */
	.word	sceCdSetEEReadMode	/* 134 */
	.word	sceCdInitEeCB		/* 135 */
	.word	sceCdReadIOPm		/* 136 */

	/* reserved 137 */
	.word	_retonly

	.word	sceCddaStInit		/* 138 */
	.word	sceCddaStRead		/* 139 */
	.word	sceCddaStSeek		/* 140 */
	.word	sceCddaStStart		/* 141 */
	.word	sceCddaStStat		/* 142 */
	.word	sceCddaStStop		/* 143 */
	.word	sceCddaStPause		/* 144 */
	.word	sceCddaStResume		/* 145 */
	.word	sceCddaStSeekF		/* 146 */
	.word	sceCdChangeThreadPriority /* 147 */

	/* reserved 148-159 */
	.rept	12
	.word	_retonly
	.endr

	.word	sceCdGetDiskType2	/* 160 */

	/* reserved 161-182 */
	.rept	22
	.word	_retonly
	.endr

	.word	-1
