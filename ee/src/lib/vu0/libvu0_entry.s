/*
 * ERX export table, matching libvu0_entry.o in the original libvu0.a.
 * Layout as libdma_entry.s -- see the comment there.
 *
 * Version 0x0101, 41 entries in slots 4..44, two reserved slots after
 * them, -1 terminator.
 */

	.file	1 "libvu0_entry.s"

	.section .rodata
libvu0_libname:
	.asciiz	"libvu0"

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
	.globl	_sceVu0_entry
	.type	_sceVu0_entry,@object
_sceVu0_entry:
	.ascii	"eRxLiB\0"
	.byte	0x41
	.word	0, 0
	.word	libvu0_libname
	.byte	1, 1, 0, 0		/* version 1.1 */
	.word	0, 0

	/* reserved */
	.word	_retonly
	.word	_retonly
	.word	_retonly
	.word	_retonly

	.word	sceVu0CopyVector
	.word	sceVu0CopyVectorXYZ
	.word	sceVu0FTOI0Vector
	.word	sceVu0FTOI4Vector
	.word	sceVu0ITOF0Vector
	.word	sceVu0ITOF4Vector
	.word	sceVu0ScaleVector
	.word	sceVu0ScaleVectorXYZ
	.word	sceVu0AddVector
	.word	sceVu0SubVector
	.word	sceVu0MulVector
	.word	sceVu0InterVector
	.word	sceVu0InterVectorXYZ
	.word	sceVu0DivVector
	.word	sceVu0DivVectorXYZ
	.word	sceVu0InnerProduct
	.word	sceVu0OuterProduct
	.word	sceVu0Normalize
	.word	sceVu0ApplyMatrix
	.word	sceVu0UnitMatrix
	.word	sceVu0CopyMatrix
	.word	sceVu0TransposeMatrix
	.word	sceVu0MulMatrix
	.word	sceVu0InversMatrix
	.word	sceVu0RotMatrixX
	.word	sceVu0RotMatrixY
	.word	sceVu0RotMatrixZ
	.word	sceVu0RotMatrix
	.word	sceVu0TransMatrix
	.word	sceVu0CameraMatrix
	.word	sceVu0NormalLightMatrix
	.word	sceVu0LightColorMatrix
	.word	sceVu0ViewScreenMatrix
	.word	sceVu0DropShadowMatrix
	.word	sceVu0ClipAll
	.word	sceVu0ClampVector
	.word	sceVu0ClipScreen
	.word	sceVu0ClipScreen3
	.word	sceVu0RotTransPersN
	.word	sceVu0RotTransPers
	.word	sceVpu0Reset

	.word	-1
