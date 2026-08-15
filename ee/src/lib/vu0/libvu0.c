/*
 * libvu0.c -- the VU0 macro-mode math library, as libvu0.o in the
 * original libvu0.a.
 *
 * Reconstructed from the shipped binary.  The original was compiled
 * from C: the object carries cc1's __gnu_compiled_c/gcc2_compiled.
 * markers, and every function except sceVu0RotMatrix and
 * sceVu0CameraMatrix is frameless -- a single __asm__ block in the
 * style of the SDK's own samples (ee/sample/basic3d/vu0/vu0.c).
 * Those two functions are plain C over the library's own entry
 * points (they are the only ones with compiler-generated frames).
 *
 * The asm blocks carry no return: the compiler's own epilogue
 * provides it, and the assembler's delay-slot pass moves the final
 * store into the jr's slot -- which is exactly how the original
 * object's tail ("jr ra; sqc2" with the store in the slot) comes
 * about.  Reconstructing the tail verbatim (jr + store + nop) would
 * emit a second epilogue and break byte parity.
 *
 * Assembler dialect: the source uses the 2.9-era gas spelling (bare
 * vfN registers, bare ACC/Q, numeric base registers in memory
 * operands).  The ps2dev build rewrites the register tokens to the
 * modern $-spelling at build time (see the Makefile).
 *
 * The two vrsqrt instructions in _sceVu0ecossin are emitted as .word:
 * neither available assembler has a mnemonic for them.
 */

#include "libvu0.h"

/* TI-mode register variables bound to a fixed GPR are accepted by the
 * 2.9 cc1 (needed for byte parity with the reference objects) but
 * rejected by gcc 15 ("register not suitable for data type").  The
 * ps2dev build is not the parity build, so it gets plain temps. */
#if defined(__GNUC__) && __GNUC__ >= 4
#define VU0REGVAR(t, v, r) register t v
#else
#define VU0REGVAR(t, v, r) register t v asm(r)
#endif


/* The original emits __ps2_libinfo__ LAST in .data (after the
 * function-local statics); declared at the end of the file to
 * reproduce the layout. */


/*
 * _sceVu0ecossin's 4-term sine/cosine polynomial, addressed from the
 * asm through an operand.  The coefficients are stored as bit
 * patterns because they are not clean Taylor terms; as floats about
 * -0.16667, 0.0083285, -1.9348e-4, 1.335e-6.  The function also
 * leaves its (cos, sin) result vector in this table, which is how
 * the RotMatrixX/Y/Z asm picks it up.
 */
static unsigned int S5432[4] = {
	0x362e9c14, 0xb94fb21f, 0x3c08873e, 0xbe2aaaa4
};

/*
 * Cosine/sine via the 4-term VU polynomial.  The sign flag selects
 * the quadrant correction after the range reduction done by the
 * RotMatrixX/Y/Z callers (they set the flag in $a3 before the jal).
 */
static float
_sceVu0ecossin(float x, int sign)
{
	float ret;
	__asm__ __volatile__("\n\
	lqc2	vf5,0x0(%1)\n\
	vmr32.w	vf6w,vf6w\n\
	vaddx.x	vf4x,vf0x,vf6x\n\
	vmul.x	vf6x,vf6x,vf6x\n\
	vmulx.yzw	vf4yzw,vf4yzw,vf0x\n\
	vmulw.xyzw	vf8,vf5,vf6w\n\
	vsub.xyzw	vf5,vf0,vf0\n\
	vmulx.xyzw	vf8,vf8,vf6x\n\
	vmulx.xyz	vf8,vf8,vf6x\n\
	vaddw.x	vf4x,vf4x,vf8w\n\
	vmulx.xy	vf8xy,vf8xy,vf6x\n\
	vaddz.x	vf4x,vf4x,vf8z\n\
	vmulx.x	vf8x,vf8x,vf6x\n\
	vaddy.x	vf4x,vf4x,vf8y\n\
	vaddx.x	vf4x,vf4x,vf8x\n\
	vaddx.xy	vf4xy,vf5xy,vf4x\n\
	vmul.x	vf7x,vf4x,vf4x\n\
	vsubx.w	vf7w,vf0w,vf7x\n\
	.word	0x4b8703bd\n\
	vwaitq\n\
	bnez	%2,_ecossin_01\n\
	vaddq.x	vf7x,vf0x,Q\n\
	b	_ecossin_02\n\
	vaddx.x	vf4x,vf5x,vf7x\n\
_ecossin_01:\n\
	vmul.x	vf7x,vf7x,vf4x\n\
	vaddq.x	vf7x,vf0x,Q\n\
_ecossin_02:\n\
	vdiv	Q,vf0w,vf7x\n\
	vmul.x	vf6x,vf6x,vf4x\n\
	vmulw.xyzw	vf6,vf6,vf7w\n\
	vwaitq\n\
	vmulq.xyzw	vf6,vf6,Q\n\
	sqc2	vf6,0x0(%1)\n\
	"
	    : "=f"(ret) : "r"(S5432), "r"(sign) : "memory");
	return ret;
}

void
sceVu0ApplyMatrix(sceVu0FVECTOR v0, sceVu0FMATRIX m, sceVu0FVECTOR v1)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,16(%1)\n\
	lqc2	vf6,32(%1)\n\
	lqc2	vf7,48(%1)\n\
	lqc2	vf8,0(%2)\n\
	vmulax.xyzw	ACC,vf4,vf8x\n\
	vmadday.xyzw	ACC,vf5,vf8y\n\
	vmaddaz.xyzw	ACC,vf6,vf8z\n\
	vmaddw.xyzw	vf9,vf7,vf8w\n\
	sqc2	vf9,0(%0)\n\
"
	    : : "r"(v0), "r"(m), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0MulMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FMATRIX m2)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,16(%1)\n\
	lqc2	vf6,32(%1)\n\
	lqc2	vf7,48(%1)\n\
	li	$7,4\n\
	_loopMulMatrix:\n\
	lqc2	vf8,0(%2)\n\
	vmulax.xyzw	ACC,vf4,vf8x\n\
	vmadday.xyzw	ACC,vf5,vf8y\n\
	vmaddaz.xyzw	ACC,vf6,vf8z\n\
	vmaddw.xyzw	vf9,vf7,vf8w\n\
	sqc2	vf9,0(%0)\n\
	addi	$7,$7,-1\n\
	addi	%2,%2,16\n\
	bne	$0,$7,_loopMulMatrix\n\
	addi	%0,%0,16\n\
"
	    : : "r"(m0), "r"(m1), "r"(m2) : "$2", "$8", "$9", "$10", "$7", "memory");
}

void
sceVu0OuterProduct(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,0(%2)\n\
	vopmula.xyz	ACC,vf4,vf5\n\
	vopmsub.xyz	vf6,vf5,vf4\n\
	vsub.w	vf6w,vf6w,vf6w\n\
	sqc2	vf6,0(%0)\n\
"
	    : : "r"(v0), "r"(v1), "r"(v2) : "$2", "$8", "$9", "$10", "memory");
}

float
sceVu0InnerProduct(sceVu0FVECTOR v0, sceVu0FVECTOR v1)
{
	float ret;
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,0(%2)\n\
	vmul.xyz	vf5,vf4,vf5\n\
	vaddy.x	vf5x,vf5x,vf5y\n\
	vaddz.x	vf5x,vf5x,vf5z\n\
	qmfc2	$2,vf5\n\
	mtc1	$2,$f0\n\
"
	    : "=f"(ret) : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
	return ret;
}

void
sceVu0Normalize(sceVu0FVECTOR v0, sceVu0FVECTOR v1)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	vmul.xyz	vf5,vf4,vf4\n\
	vaddy.x	vf5x,vf5x,vf5y\n\
	vaddz.x	vf5x,vf5x,vf5z\n\
	c2	0x503bd\n\
	vwaitq\n\
	vaddq.x	vf5x,vf0x,Q\n\
	vnop\n\
	vnop\n\
	vdiv	Q,vf0w,vf5x\n\
	vsub.xyzw	vf6,vf0,vf0\n\
	vwaitq\n\
	vmulq.xyz	vf6,vf4,Q\n\
	sqc2	vf6,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0TransposeMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1)
{
	/* The permutation code runs in fixed registers (as in the
	 * object); the LAST store is plain C so cc1's scheduler drops it
	 * into the jr delay slot, matching the original's tail. */
	VU0REGVAR(long128, t3, "$11");

	__asm__ __volatile__("	lq	$8,0(%2)\n\
	lq	$9,16(%2)\n\
	lq	$10,32(%2)\n\
	lq	$11,48(%2)\n\
	pextlw	$12,$9,$8\n\
	pextuw	$13,$9,$8\n\
	pextlw	$14,$11,$10\n\
	pextuw	$15,$11,$10\n\
	pcpyld	$8,$14,$12\n\
	pcpyud	$9,$12,$14\n\
	pcpyld	$10,$15,$13\n\
	pcpyud	$11,$13,$15\n\
	sq	$8,0(%1)\n\
	sq	$9,16(%1)\n\
	sq	$10,32(%1)\n\
"
	    : "=r"(t3) : "r"(m0), "r"(m1)
	    : "$2", "$8", "$9", "$10", "$12", "$13", "$14", "$15",
	      "memory");
	((long128 *)m0)[3] = t3;
}

void
sceVu0InversMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1)
{
	__asm__ __volatile__("	lq	$8,0(%1)\n\
	lq	$9,16(%1)\n\
	lq	$10,32(%1)\n\
	lqc2	vf4,48(%1)\n\
	vmove.xyzw	vf5,vf4\n\
	vsub.xyz	vf4,vf4,vf4\n\
	vmove.xyzw	vf9,vf4\n\
	qmfc2	$11,vf4\n\
	pextlw	$12,$9,$8\n\
	pextuw	$13,$9,$8\n\
	pextlw	$14,$11,$10\n\
	pextuw	$15,$11,$10\n\
	pcpyld	$8,$14,$12\n\
	pcpyud	$9,$12,$14\n\
	pcpyld	$10,$15,$13\n\
	qmtc2	$8,vf6\n\
	qmtc2	$9,vf7\n\
	qmtc2	$10,vf8\n\
	vmulax.xyz	ACC,vf6,vf5x\n\
	vmadday.xyz	ACC,vf7,vf5y\n\
	vmaddz.xyz	vf4,vf8,vf5z\n\
	vsub.xyz	vf4,vf9,vf4\n\
	sq	$8,0(%0)\n\
	sq	$9,16(%0)\n\
	sq	$10,32(%0)\n\
	sqc2	vf4,48(%0)\n\
"
	    : : "r"(m0), "r"(m1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0DivVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, float q)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	mfc1	$8,$f12\n\
	qmtc2	$8,vf5\n\
	vdiv	Q,vf0w,vf5x\n\
	vwaitq\n\
	vmulq.xyzw	vf4,vf4,Q\n\
	sqc2	vf4,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0DivVectorXYZ(sceVu0FVECTOR v0, sceVu0FVECTOR v1, float q)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	mfc1	$8,$f12\n\
	qmtc2	$8,vf5\n\
	vdiv	Q,vf0w,vf5x\n\
	vwaitq\n\
	vmulq.xyz	vf4,vf4,Q\n\
	sqc2	vf4,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0InterVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2, float r)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,0(%2)\n\
	mfc1	$8,$f12\n\
	qmtc2	$8,vf6\n\
	vaddw.x	vf7x,vf0x,vf0w\n\
	vsub.x	vf8x,vf7x,vf6x\n\
	vmulax.xyzw	ACC,vf4,vf6x\n\
	vmaddx.xyzw	vf9,vf5,vf8x\n\
	sqc2	vf9,0(%0)\n\
"
	    : : "r"(v0), "r"(v1), "r"(v2) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0AddVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,0(%2)\n\
	vadd.xyzw	vf6,vf4,vf5\n\
	sqc2	vf6,0(%0)\n\
"
	    : : "r"(v0), "r"(v1), "r"(v2) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0SubVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,0(%2)\n\
	vsub.xyzw	vf6,vf4,vf5\n\
	sqc2	vf6,0(%0)\n\
"
	    : : "r"(v0), "r"(v1), "r"(v2) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0MulVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,0(%2)\n\
	vmul.xyzw	vf6,vf4,vf5\n\
	sqc2	vf6,0(%0)\n\
"
	    : : "r"(v0), "r"(v1), "r"(v2) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0ScaleVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, float s)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	mfc1	$8,$f12\n\
	qmtc2	$8,vf5\n\
	vmulx.xyzw	vf6,vf4,vf5x\n\
	sqc2	vf6,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0TransMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FVECTOR tv)
{
	__asm__ __volatile__("	lqc2	vf4,0(%2)\n\
	lqc2	vf5,48(%1)\n\
	lq	$7,0(%1)\n\
	lq	$8,16(%1)\n\
	lq	$9,32(%1)\n\
	vadd.xyz	vf5,vf5,vf4\n\
	sq	$7,0(%0)\n\
	sq	$8,16(%0)\n\
	sq	$9,32(%0)\n\
	sqc2	vf5,48(%0)\n\
"
	    : : "r"(m0), "r"(m1), "r"(tv) : "$2", "$8", "$9", "$10", "$7", "memory");
}

void
sceVu0CopyVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1)
{
	/* The original's final store rides in the jr delay slot: only
	 * cc1's scheduler can put it there, so the load stays in the
	 * template (fixed register, like the object's a2) and the store
	 * is plain C. */
	VU0REGVAR(long128, t, "$6");

	__asm__ __volatile__("lq	%0,0(%1)\n	"
	    : "=r"(t) : "r"(v1));
	*(long128 *)v0 = t;
}

void
sceVu0CopyMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1)
{
	/* Pure C with fixed registers: cc1 emits the loads in address
	 * order and (with instruction scheduling off) the stores in
	 * address order with the last one in the jr delay slot --
	 * exactly the object's shape. */
	VU0REGVAR(long128, t0, "$6");
	VU0REGVAR(long128, t1, "$7");
	VU0REGVAR(long128, t2, "$8");
	VU0REGVAR(long128, t3, "$9");

	t0 = ((long128 *)m1)[0];
	t1 = ((long128 *)m1)[1];
	t2 = ((long128 *)m1)[2];
	t3 = ((long128 *)m1)[3];
	((long128 *)m0)[0] = t0;
	((long128 *)m0)[1] = t1;
	((long128 *)m0)[2] = t2;
	((long128 *)m0)[3] = t3;
}

void
sceVu0FTOI4Vector(sceVu0IVECTOR v0, sceVu0FVECTOR v1)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	vftoi4.xyzw	vf5,vf4\n\
	sqc2	vf5,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0FTOI0Vector(sceVu0IVECTOR v0, sceVu0FVECTOR v1)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	vftoi0.xyzw	vf5,vf4\n\
	sqc2	vf5,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0ITOF4Vector(sceVu0FVECTOR v0, sceVu0IVECTOR v1)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	vitof4.xyzw	vf5,vf4\n\
	sqc2	vf5,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0ITOF0Vector(sceVu0FVECTOR v0, sceVu0IVECTOR v1)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	vitof0.xyzw	vf5,vf4\n\
	sqc2	vf5,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0UnitMatrix(sceVu0FMATRIX m)
{
	__asm__ __volatile__("	vsub.xyzw	vf4,vf0,vf0\n\
	vadd.w	vf4w,vf4w,vf0w\n\
	vmr32.xyzw	vf5,vf4\n\
	vmr32.xyzw	vf6,vf5\n\
	vmr32.xyzw	vf7,vf6\n\
	sqc2	vf4,48(%0)\n\
	sqc2	vf5,32(%0)\n\
	sqc2	vf6,16(%0)\n\
	sqc2	vf7,0(%0)\n\
"
	    : : "r"(m) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0RotMatrixZ(sceVu0FMATRIX m0, sceVu0FMATRIX m1, float rz)
{
	__asm__ __volatile__("	mtc1	$0,$f0\n\
	c.lt.s	$f12,$f0\n\
	lui	$1,0x3fc9\n\
	ori	$1,$1,0xfdb\n\
	mtc1	$1,$f0\n\
	bc1f	_RotMatrixZ_01\n\
	nop\n\
	add.s	$f12,$f0,$f12\n\
	j	_RotMatrixZ_02\n\
	li	$7,1\n\
	_RotMatrixZ_01:\n\
	sub.s	$f12,$f0,$f12\n\
	daddu	$7,$0,$0\n\
	_RotMatrixZ_02:\n\
	mfc1	$8,$f12\n\
	qmtc2	$8,vf6\n\
	daddu	$6,$31,$0\n\
	jal	_sceVu0ecossin\n\
	nop\n\
	daddu	$31,$6,$0\n\
	vmove.xyzw	vf6,vf5\n\
	vmove.xyzw	vf7,vf5\n\
	vmove.xyzw	vf9,vf0\n\
	vsub.xyz	vf9,vf9,vf9\n\
	vmr32.xyzw	vf8,vf9\n\
	vsub.zw	vf4zw,vf4zw,vf4zw\n\
	vaddx.y	vf6y,vf5y,vf4x\n\
	vaddy.x	vf6x,vf5x,vf4y\n\
	vsubx.x	vf7x,vf5x,vf4x\n\
	vaddy.y	vf7y,vf5y,vf4y\n\
	li	$7,4\n\
	_loopRotMatrixZ:\n\
	lqc2	vf4,0(%1)\n\
	vmulax.xyzw	ACC,vf6,vf4x\n\
	vmadday.xyzw	ACC,vf7,vf4y\n\
	vmaddaz.xyzw	ACC,vf8,vf4z\n\
	vmaddw.xyzw	vf5,vf9,vf4w\n\
	sqc2	vf5,0(%0)\n\
	addi	$7,$7,-1\n\
	addi	%1,%1,16\n\
	bne	$0,$7,_loopRotMatrixZ\n\
	addi	%0,%0,16\n\
"
	    : : "r"(m0), "r"(m1) : "$2", "$8", "$9", "$10", "$6", "$7", "memory");
}

void
sceVu0RotMatrixX(sceVu0FMATRIX m0, sceVu0FMATRIX m1, float rx)
{
	__asm__ __volatile__("	mtc1	$0,$f0\n\
	c.lt.s	$f12,$f0\n\
	lui	$1,0x3fc9\n\
	ori	$1,$1,0xfdb\n\
	mtc1	$1,$f0\n\
	bc1f	_RotMatrixX_01\n\
	nop\n\
	add.s	$f12,$f0,$f12\n\
	j	_RotMatrixX_02\n\
	li	$7,1\n\
	_RotMatrixX_01:\n\
	sub.s	$f12,$f0,$f12\n\
	daddu	$7,$0,$0\n\
	_RotMatrixX_02:\n\
	mfc1	$8,$f12\n\
	qmtc2	$8,vf6\n\
	daddu	$6,$31,$0\n\
	jal	_sceVu0ecossin\n\
	nop\n\
	daddu	$31,$6,$0\n\
	vmove.xyzw	vf6,vf5\n\
	vmove.xyzw	vf7,vf5\n\
	vmove.xyzw	vf8,vf5\n\
	vmove.xyzw	vf9,vf5\n\
	vaddw.x	vf6x,vf5x,vf0w\n\
	vaddw.w	vf9w,vf5w,vf0w\n\
	vsub.zw	vf4zw,vf4zw,vf4zw\n\
	vaddx.z	vf7z,vf5z,vf4x\n\
	vaddy.y	vf7y,vf5y,vf4y\n\
	vsubx.y	vf8y,vf5y,vf4x\n\
	vaddy.z	vf8z,vf5z,vf4y\n\
	li	$7,4\n\
	_loopRotMatrixX:\n\
	lqc2	vf4,0(%1)\n\
	vmulax.xyzw	ACC,vf6,vf4x\n\
	vmadday.xyzw	ACC,vf7,vf4y\n\
	vmaddaz.xyzw	ACC,vf8,vf4z\n\
	vmaddw.xyzw	vf5,vf9,vf4w\n\
	sqc2	vf5,0(%0)\n\
	addi	$7,$7,-1\n\
	addi	%1,%1,16\n\
	bne	$0,$7,_loopRotMatrixX\n\
	addi	%0,%0,16\n\
"
	    : : "r"(m0), "r"(m1) : "$2", "$8", "$9", "$10", "$6", "$7", "memory");
}

void
sceVu0RotMatrixY(sceVu0FMATRIX m0, sceVu0FMATRIX m1, float ry)
{
	__asm__ __volatile__("	mtc1	$0,$f0\n\
	c.lt.s	$f12,$f0\n\
	lui	$1,0x3fc9\n\
	ori	$1,$1,0xfdb\n\
	mtc1	$1,$f0\n\
	bc1f	_RotMatrixY_01\n\
	nop\n\
	add.s	$f12,$f0,$f12\n\
	j	_RotMatrixY_02\n\
	li	$7,1\n\
	_RotMatrixY_01:\n\
	sub.s	$f12,$f0,$f12\n\
	daddu	$7,$0,$0\n\
	_RotMatrixY_02:\n\
	mfc1	$8,$f12\n\
	qmtc2	$8,vf6\n\
	daddu	$6,$31,$0\n\
	jal	_sceVu0ecossin\n\
	nop\n\
	daddu	$31,$6,$0\n\
	vmove.xyzw	vf6,vf5\n\
	vmove.xyzw	vf7,vf5\n\
	vmove.xyzw	vf8,vf5\n\
	vmove.xyzw	vf9,vf5\n\
	vaddw.y	vf7y,vf5y,vf0w\n\
	vaddw.w	vf9w,vf5w,vf0w\n\
	vsub.zw	vf4zw,vf4zw,vf4zw\n\
	vsubx.z	vf6z,vf5z,vf4x\n\
	vaddy.x	vf6x,vf5x,vf4y\n\
	vaddx.x	vf8x,vf5x,vf4x\n\
	vaddy.z	vf8z,vf5z,vf4y\n\
	li	$7,4\n\
	_loopRotMatrixY:\n\
	lqc2	vf4,0(%1)\n\
	vmulax.xyzw	ACC,vf6,vf4x\n\
	vmadday.xyzw	ACC,vf7,vf4y\n\
	vmaddaz.xyzw	ACC,vf8,vf4z\n\
	vmaddw.xyzw	vf5,vf9,vf4w\n\
	sqc2	vf5,0(%0)\n\
	addi	$7,$7,-1\n\
	addi	%1,%1,16\n\
	bne	$0,$7,_loopRotMatrixY\n\
	addi	%0,%0,16\n\
"
	    : : "r"(m0), "r"(m1) : "$2", "$8", "$9", "$10", "$6", "$7", "memory");
}

void
sceVu0ClampVector(sceVu0FVECTOR v0, sceVu0FVECTOR v1, float min, float max)
{
	__asm__ __volatile__("	mfc1	$8,$f12\n\
	mfc1	$9,$f13\n\
	lqc2	vf6,0(%1)\n\
	qmtc2	$8,vf4\n\
	qmtc2	$9,vf5\n\
	vmaxx.xyzw	vf6,vf6,vf4x\n\
	vminix.xyzw	vf6,vf6,vf5x\n\
	sqc2	vf6,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0NormalLightMatrix(sceVu0FMATRIX m, sceVu0FVECTOR l0, sceVu0FVECTOR l1, sceVu0FVECTOR l2)
{
	__asm__ __volatile__("	addiu	$29,$29,-96\n\
	swc1	$f20,80($29)\n\
	lui	$1,0xbf80\n\
	mtc1	$1,$f20\n\
	sd	$16,16($29)\n\
	daddu	$16,%0,$0\n\
	sd	$18,48($29)\n\
	sd	$17,32($29)\n\
	daddu	$18,%3,$0\n\
	daddu	$17,%2,$0\n\
	mov.s	$f12,$f20\n\
	sd	$31,64($29)\n\
	jal	sceVu0ScaleVector\n\
	daddu	%0,$29,$0\n\
	daddu	%0,$16,$0\n\
	jal	sceVu0Normalize\n\
	daddu	%1,$29,$0\n\
	daddu	%1,$17,$0\n\
	mov.s	$f12,$f20\n\
	jal	sceVu0ScaleVector\n\
	daddu	%0,$29,$0\n\
	addiu	%0,$16,16\n\
	jal	sceVu0Normalize\n\
	daddu	%1,$29,$0\n\
	daddu	%1,$18,$0\n\
	mov.s	$f12,$f20\n\
	jal	sceVu0ScaleVector\n\
	daddu	%0,$29,$0\n\
	addiu	%0,$16,32\n\
	jal	sceVu0Normalize\n\
	daddu	%1,$29,$0\n\
	mtc1	$0,$f0\n\
	daddu	%0,$16,$0\n\
	lui	$1,0x3f80\n\
	mtc1	$1,$f1\n\
	daddu	%1,%0,$0\n\
	swc1	$f0,48($16)\n\
	swc1	$f1,60($16)\n\
	swc1	$f0,56($16)\n\
	jal	sceVu0TransposeMatrix\n\
	swc1	$f0,52($16)\n\
	ld	$31,64($29)\n\
	ld	$18,48($29)\n\
	ld	$17,32($29)\n\
	ld	$16,16($29)\n\
	lwc1	$f20,80($29)\n\
	addiu	$29,$29,96\n\
"
	    : : "r"(m), "r"(l0), "r"(l1), "r"(l2) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0LightColorMatrix(sceVu0FMATRIX m, sceVu0FVECTOR c0, sceVu0FVECTOR c1, sceVu0FVECTOR c2, sceVu0FVECTOR a)
{
	__asm__ __volatile__("	addiu	$29,$29,-80\n\
	sd	$16,0($29)\n\
	daddu	$16,%0,$0\n\
	sd	$19,48($29)\n\
	sd	$18,32($29)\n\
	daddu	$19,$8,$0\n\
	sd	$17,16($29)\n\
	daddu	$18,%3,$0\n\
	sd	$31,64($29)\n\
	jal	sceVu0CopyVector\n\
	daddu	$17,%2,$0\n\
	daddu	%1,$17,$0\n\
	jal	sceVu0CopyVector\n\
	addiu	%0,$16,16\n\
	daddu	%1,$18,$0\n\
	jal	sceVu0CopyVector\n\
	addiu	%0,$16,32\n\
	addiu	%0,$16,48\n\
	daddu	%1,$19,$0\n\
	ld	$31,64($29)\n\
	ld	$19,48($29)\n\
	ld	$18,32($29)\n\
	ld	$17,16($29)\n\
	ld	$16,0($29)\n\
	j	sceVu0CopyVector\n\
	addiu	$29,$29,80\n\
"
	    : : "r"(m), "r"(c0), "r"(c1), "r"(c2) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0ViewScreenMatrix(sceVu0FMATRIX m, float scrz, float ax, float ay, float cx, float cy, float zmin, float zmax, float nearz, float farz)
{
	__asm__ __volatile__("	addiu	$29,$29,-160\n\
	neg.s	$f0,$f17\n\
	swc1	$f20,96($29)\n\
	neg.s	$f20,$f18\n\
	lwc1	$f1,160($29)\n\
	swc1	$f21,104($29)\n\
	add.s	$f0,$f0,$f18\n\
	mul.s	$f21,$f1,$f19\n\
	sd	$16,64($29)\n\
	mul.s	$f20,$f20,$f19\n\
	daddu	$16,%0,$0\n\
	mul.s	$f17,$f17,$f1\n\
	swc1	$f26,144($29)\n\
	neg.s	$f19,$f19\n\
	swc1	$f25,136($29)\n\
	mul.s	$f21,$f21,$f0\n\
	swc1	$f24,128($29)\n\
	add.s	$f20,$f20,$f17\n\
	swc1	$f23,120($29)\n\
	add.s	$f19,$f19,$f1\n\
	swc1	$f22,112($29)\n\
	mov.s	$f22,$f12\n\
	mov.s	$f24,$f13\n\
	mov.s	$f23,$f14\n\
	mov.s	$f26,$f15\n\
	nop\n\
	nop\n\
	div.s	$f21,$f21,$f19\n\
	nop\n\
	nop\n\
	div.s	$f20,$f20,$f19\n\
	sd	$31,80($29)\n\
	jal	sceVu0UnitMatrix\n\
	mov.s	$f25,$f16\n\
	lui	$1,0x3f80\n\
	mtc1	$1,$f0\n\
	daddu	%0,$29,$0\n\
	swc1	$f22,20($16)\n\
	swc1	$f22,0($16)\n\
	sw	$0,40($16)\n\
	sw	$0,60($16)\n\
	swc1	$f0,44($16)\n\
	jal	sceVu0UnitMatrix\n\
	swc1	$f0,56($16)\n\
	daddu	%0,$16,$0\n\
	swc1	$f24,0($29)\n\
	swc1	$f23,20($29)\n\
	daddu	$5,$29,$0\n\
	swc1	$f21,40($29)\n\
	daddu	$6,%0,$0\n\
	swc1	$f26,48($29)\n\
	swc1	$f25,52($29)\n\
	jal	sceVu0MulMatrix\n\
	swc1	$f20,56($29)\n\
	ld	$31,80($29)\n\
	ld	$16,64($29)\n\
	lwc1	$f26,144($29)\n\
	lwc1	$f25,136($29)\n\
	lwc1	$f24,128($29)\n\
	lwc1	$f23,120($29)\n\
	lwc1	$f22,112($29)\n\
	lwc1	$f21,104($29)\n\
	lwc1	$f20,96($29)\n\
	addiu	$29,$29,160\n\
"
	    : : "r"(m) : "$2", "$8", "$9", "$10", "$5", "$6", "memory");
}

void
sceVu0DropShadowMatrix(sceVu0FMATRIX m, sceVu0FVECTOR lp, float a, float b, float c, int mode)
{
	__asm__ __volatile__("	mov.s	$f16,$f12\n\
	beqz	%2,sceVu0DropShadowMatrix+0xb0\n\
	mov.s	$f15,$f13\n\
	lwc1	$f1,0(%1)\n\
	lwc1	$f2,4(%1)\n\
	mul.s	$f9,$f16,$f1\n\
	lwc1	$f3,8(%1)\n\
	mul.s	$f10,$f15,$f2\n\
	lui	$1,0x3f80\n\
	mtc1	$1,$f5\n\
	mul.s	$f6,$f14,$f3\n\
	swc1	$f16,12(%0)\n\
	neg.s	$f7,$f1\n\
	swc1	$f15,28(%0)\n\
	add.s	$f0,$f9,$f10\n\
	swc1	$f14,44(%0)\n\
	neg.s	$f4,$f2\n\
	swc1	$f7,48(%0)\n\
	neg.s	$f8,$f3\n\
	add.s	$f0,$f0,$f6\n\
	swc1	$f4,52(%0)\n\
	mul.s	$f7,$f15,$f1\n\
	mul.s	$f4,$f16,$f2\n\
	swc1	$f8,56(%0)\n\
	sub.s	$f0,$f5,$f0\n\
	mul.s	$f1,$f14,$f1\n\
	swc1	$f7,16(%0)\n\
	mul.s	$f2,$f14,$f2\n\
	swc1	$f4,4(%0)\n\
	sub.s	$f5,$f0,$f5\n\
	add.s	$f9,$f9,$f0\n\
	swc1	$f1,32(%0)\n\
	add.s	$f10,$f10,$f0\n\
	swc1	$f2,36(%0)\n\
	add.s	$f6,$f6,$f0\n\
	swc1	$f5,60(%0)\n\
	mul.s	$f0,$f16,$f3\n\
	swc1	$f9,0(%0)\n\
	mul.s	$f3,$f15,$f3\n\
	swc1	$f10,20(%0)\n\
	swc1	$f6,40(%0)\n\
	swc1	$f0,8(%0)\n\
	jr	$31\n\
	swc1	$f3,24(%0)\n\
	lwc1	$f2,0(%1)\n\
	lwc1	$f4,4(%1)\n\
	mul.s	$f5,$f16,$f2\n\
	lwc1	$f7,8(%1)\n\
	mul.s	$f6,$f15,$f4\n\
	lui	$1,0xbf80\n\
	mtc1	$1,$f1\n\
	mul.s	$f8,$f14,$f7\n\
	sw	$0,12(%0)\n\
	neg.s	$f9,$f2\n\
	sw	$0,28(%0)\n\
	add.s	$f0,$f5,$f6\n\
	sw	$0,44(%0)\n\
	mul.s	$f10,$f14,$f4\n\
	neg.s	$f11,$f4\n\
	add.s	$f0,$f0,$f8\n\
	mul.s	$f3,$f15,$f2\n\
	mul.s	$f12,$f16,$f7\n\
	nop\n\
	nop\n\
	div.s	$f1,$f1,$f0\n\
	sub.s	$f5,$f5,$f0\n\
	sub.s	$f6,$f6,$f0\n\
	sub.s	$f8,$f8,$f0\n\
	mul.s	$f13,$f15,$f7\n\
	neg.s	$f0,$f0\n\
	mul.s	$f2,$f14,$f2\n\
	mul.s	$f4,$f16,$f4\n\
	neg.s	$f7,$f7\n\
	mul.s	$f0,$f1,$f0\n\
	mul.s	$f5,$f1,$f5\n\
	mul.s	$f3,$f1,$f3\n\
	mul.s	$f2,$f1,$f2\n\
	swc1	$f0,60(%0)\n\
	mul.s	$f9,$f1,$f9\n\
	swc1	$f5,0(%0)\n\
	mul.s	$f4,$f1,$f4\n\
	swc1	$f3,16(%0)\n\
	mul.s	$f6,$f1,$f6\n\
	swc1	$f2,32(%0)\n\
	mul.s	$f10,$f1,$f10\n\
	swc1	$f9,48(%0)\n\
	mul.s	$f11,$f1,$f11\n\
	swc1	$f4,4(%0)\n\
	mul.s	$f12,$f1,$f12\n\
	swc1	$f6,20(%0)\n\
	mul.s	$f13,$f1,$f13\n\
	swc1	$f10,36(%0)\n\
	mul.s	$f8,$f1,$f8\n\
	swc1	$f11,52(%0)\n\
	mul.s	$f1,$f1,$f7\n\
	swc1	$f12,8(%0)\n\
	swc1	$f13,24(%0)\n\
	swc1	$f8,40(%0)\n\
	swc1	$f1,56(%0)\n\
"
	    : : "r"(m), "r"(lp), "r"(mode) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0RotTransPersN(sceVu0IVECTOR *v0, sceVu0FMATRIX m0, sceVu0FVECTOR *v1, int n, int mode)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,16(%1)\n\
	lqc2	vf6,32(%1)\n\
	lqc2	vf7,48(%1)\n\
	_rotTPN_loop:\n\
	lqc2	vf8,0(%2)\n\
	vmulax.xyzw	ACC,vf4,vf8x\n\
	vmadday.xyzw	ACC,vf5,vf8y\n\
	vmaddaz.xyzw	ACC,vf6,vf8z\n\
	vmaddw.xyzw	vf9,vf7,vf8w\n\
	vdiv	Q,vf0w,vf9w\n\
	vwaitq\n\
	vmulq.xyz	vf9,vf9,Q\n\
	beqz	$8,_rotTPN\n\
	vftoi4.xyzw	vf10,vf9\n\
	vftoi0.zw	vf10zw,vf9zw\n\
	_rotTPN:\n\
	sqc2	vf10,0(%0)\n\
	addi	%3,%3,-1\n\
	addi	%2,%2,16\n\
	bne	$0,%3,_rotTPN_loop\n\
	addi	%0,%0,16\n\
"
	    : : "r"(*v0), "r"(m0), "r"(*v1), "r"(n) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0RotTransPers(sceVu0IVECTOR v0, sceVu0FMATRIX m0, sceVu0FVECTOR v1, int mode)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,16(%1)\n\
	lqc2	vf6,32(%1)\n\
	lqc2	vf7,48(%1)\n\
	lqc2	vf8,0(%2)\n\
	vmulax.xyzw	ACC,vf4,vf8x\n\
	vmadday.xyzw	ACC,vf5,vf8y\n\
	vmaddaz.xyzw	ACC,vf6,vf8z\n\
	vmaddw.xyzw	vf9,vf7,vf8w\n\
	vdiv	Q,vf0w,vf9w\n\
	vwaitq\n\
	vmulq.xyz	vf9,vf9,Q\n\
	beqz	%3,_rotTP\n\
	vftoi4.xyzw	vf10,vf9\n\
	vftoi0.zw	vf10zw,vf9zw\n\
	_rotTP:\n\
	sqc2	vf10,0(%0)\n\
"
	    : : "r"(v0), "r"(m0), "r"(v1), "r"(mode) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0CopyVectorXYZ(sceVu0FVECTOR v0, sceVu0FVECTOR v1)
{
	__asm__ __volatile__("	lwc1	$f0,0(%1)\n\
	swc1	$f0,0(%0)\n\
	lwc1	$f1,4(%1)\n\
	swc1	$f1,4(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "memory");
	/* third component in plain C: its store lands in the jr slot */
	*(float *)((char *)v0 + 8) = *(float *)((char *)v1 + 8);
}

void
sceVu0InterVectorXYZ(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2, float r)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	lqc2	vf5,0(%2)\n\
	mfc1	$8,$f12\n\
	qmtc2	$8,vf6\n\
	vmove.w	vf9w,vf4w\n\
	vaddw.x	vf7x,vf0x,vf0w\n\
	vsub.x	vf8x,vf7x,vf6x\n\
	vmulax.xyz	ACC,vf4,vf6x\n\
	vmaddx.xyz	vf9,vf5,vf8x\n\
	sqc2	vf9,0(%0)\n\
"
	    : : "r"(v0), "r"(v1), "r"(v2) : "$2", "$8", "$9", "$10", "memory");
}

void
sceVu0ScaleVectorXYZ(sceVu0FVECTOR v0, sceVu0FVECTOR v1, float s)
{
	__asm__ __volatile__("	lqc2	vf4,0(%1)\n\
	mfc1	$8,$f12\n\
	qmtc2	$8,vf5\n\
	vmulx.xyz	vf4,vf4,vf5x\n\
	sqc2	vf4,0(%0)\n\
"
	    : : "r"(v0), "r"(v1) : "$2", "$8", "$9", "$10", "memory");
}

int
sceVu0ClipScreen(sceVu0FVECTOR v0)
{
	register int ret asm("$2");

	__asm__ __volatile__("	vsub.xyzw	vf4,vf0,vf0\n\
	lui	$2,0x4580\n\
	dsll	$2,$2,0x10\n\
	ori	$2,$2,0x4580\n\
	dsll	$2,$2,0x10\n\
	lqc2	vf7,0(%1)\n\
	qmtc2	$2,vf6\n\
	ctc2	$0,$vi16\n\
	vsub.xyw	vf5xyw,vf7xyw,vf4xyw\n\
	vsub.xy	vf5xy,vf6xy,vf7xy\n\
	vnop\n\
	vnop\n\
	vnop\n\
	vnop\n\
	vnop\n\
	cfc2	$2,$vi16\n\
"
	    : "=r"(ret) : "r"(v0) : "$8", "$9", "$10", "memory");
	/* the masked status goes through cc1: the andi lands in the
	 * jr delay slot, exactly like the object */
	return ret & 0xc0;
}

int
sceVu0ClipScreen3(sceVu0FVECTOR v0, sceVu0FVECTOR v1, sceVu0FVECTOR v2)
{
	register int ret asm("$2");

	__asm__ __volatile__("	vsub.xyzw	vf4,vf0,vf0\n\
	lui	$2,0x4580\n\
	dsll	$2,$2,0x10\n\
	ori	$2,$2,0x4580\n\
	dsll	$2,$2,0x10\n\
	lqc2	vf6,0(%1)\n\
	lqc2	vf8,0(%2)\n\
	lqc2	vf9,0(%3)\n\
	qmtc2	$2,vf7\n\
	ctc2	$0,$vi16\n\
	vsub.xyw	vf5xyw,vf6xyw,vf4xyw\n\
	vsub.xy	vf5xy,vf7xy,vf6xy\n\
	vsub.xyw	vf5xyw,vf8xyw,vf4xyw\n\
	vsub.xy	vf5xy,vf7xy,vf8xy\n\
	vsub.xyw	vf5xyw,vf9xyw,vf4xyw\n\
	vsub.xy	vf5xy,vf7xy,vf9xy\n\
	vnop\n\
	vnop\n\
	vnop\n\
	vnop\n\
	vnop\n\
	cfc2	$2,$vi16\n\
"
	    : "=r"(ret) : "r"(v0), "r"(v1), "r"(v2)
	    : "$8", "$9", "$10", "memory");
	return ret & 0xc0;
}

int
sceVu0ClipAll(sceVu0FVECTOR minv, sceVu0FVECTOR maxv, sceVu0FMATRIX ms, sceVu0FVECTOR *vm, int n)
{
	register int ret asm("$2");

	__asm__ __volatile__("	lqc2	vf8,0(%4)\n\
	lqc2	vf4,0(%3)\n\
	lqc2	vf5,16(%3)\n\
	lqc2	vf6,32(%3)\n\
	lqc2	vf7,48(%3)\n\
	lqc2	vf9,0(%1)\n\
	lqc2	vf10,0(%2)\n\
	lqc2	vf11,0(%1)\n\
	lqc2	vf12,0(%2)\n\
	loop_clip_all:\n\
	vmulax.xyzw	ACC,vf4,vf8x\n\
	vmadday.xyzw	ACC,vf5,vf8y\n\
	vmaddaz.xyzw	ACC,vf6,vf8z\n\
	vmaddw.xyzw	vf8,vf7,vf8w\n\
	vmulw.xyz	vf11,vf9,vf8w\n\
	vmulw.xyz	vf12,vf10,vf8w\n\
	vnop\n\
	vnop\n\
	ctc2	$0,$vi16\n\
	vsub.xyw	vf11xyw,vf8xyw,vf11xyw\n\
	vsub.xyw	vf12xyw,vf12xyw,vf8xyw\n\
	vmove.w	vf11w,vf9w\n\
	vmove.w	vf12w,vf10w\n\
	vnop\n\
	addi	%4,%4,16\n\
	lqc2	vf8,0(%4)\n\
	addi	$8,$8,-1\n\
	cfc2	$2,$vi16\n\
	andi	$2,$2,0xc0\n\
	beqz	$2,end_clip_all\n\
	nop\n\
	bne	$0,$8,loop_clip_all\n\
	addi	$2,$0,1\n\
	end_clip_all:\n\
"
	    : "=r"(ret) : "r"(minv), "r"(maxv), "r"(ms), "r"(*vm), "r"(n) : "$8", "$9", "$10", "memory");
	return ret;
}


/*
 * sceVu0RotMatrix and sceVu0CameraMatrix are plain C over the
 * library's own entry points -- the only two functions with
 * compiler-generated frames in the original object.  Note the
 * original ignores the m1 argument to sceVu0RotMatrix (it applies
 * the three rotations to m0 in place); reproduced for parity.
 */
void
sceVu0RotMatrix(sceVu0FMATRIX m0, sceVu0FMATRIX m1, sceVu0FVECTOR rot)
{
	sceVu0RotMatrixZ(m0, m0, rot[2]);
	sceVu0RotMatrixY(m0, m0, rot[1]);
	sceVu0RotMatrixX(m0, m0, rot[0]);
}

void
sceVu0CameraMatrix(sceVu0FMATRIX m, sceVu0FVECTOR p, sceVu0FVECTOR zd,
    sceVu0FVECTOR yd)
{
	sceVu0FMATRIX work;
	sceVu0FVECTOR workv, workd, workp;

	sceVu0UnitMatrix(work);
	sceVu0OuterProduct(workv, yd, zd);
	sceVu0Normalize((float *)work, workv);
	sceVu0Normalize(workd, zd);
	sceVu0OuterProduct(workp, workv, (float *)work);
	sceVu0TransMatrix(work, work, p);
	sceVu0InversMatrix(m, work);
}

/* See the note near the top of the file: emitted last on purpose. */
static char __ps2_libinfo__[16] = "PsIIlibvu0  3000";

/*
 * The VIF register list Vpu0Reset streams into the VIF0 FIFO.  The
 * block-scope static reproduces the original's mangled symbol
 * (init_vif_regs.N).
 */
void
sceVpu0Reset(void)
{
	static unsigned int init_vif_regs[8] = {
		0x01000404, 0x20000000, 0, 0x05000000, 0x04000000, 0, 0, 0
	};

	__asm__ __volatile__("\n\
	lui	$2,0x1000\n\
	lui	%0,0x1000\n\
	ori	$2,$2,0x3830\n\
	ori	%0,%0,0x3820\n\
	sw	$0,0($2)\n\
	lui	$3,0x1000\n\
	sw	$0,0(%0)\n\
	ori	$3,$3,0x3810\n\
	li	$2,1\n\
	sw	$2,0($3)\n\
	cfc2	$8,$vi28\n\
	ori	$8,$8,0x2\n\
	ctc2	$8,$vi28\n\
	sync.p\n\
	lq	$2,0(%0)\n\
	sq	$2,0(%1)\n\
	lq	$3,16(%0)\n\
	sq	$3,0(%1)\n\
	"
	    : : "r"(init_vif_regs), "r"((void *)0x10004000) : "$2", "$3", "$8", "memory");
}
