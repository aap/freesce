/* tlbtrap.s -- 2.0 libkernl member tlbtrap.o.  Brand new at 2.0, and
 * unlike every other 2.0 member landed so far, genuinely hand-written
 * assembly, not C: SCE's own object retains its compilation-unit name
 * as "tlbtrap.s" (the FILE symbol, confirmed from the object -- every
 * other member's FILE symbol reads "*.c").  These are the TLB-refill
 * and debug exception VECTOR bodies tlbfunc.o's SetTLBHandler/
 * SetDebugHandler install: privileged, fixed-shape code that saves
 * the interrupted machine state, then escapes the restricted
 * exception context (Status.EXL set, `k0`/`k1` the only usable
 * scratch registers, no valid C stack) into ordinary function-call
 * context before invoking a user-supplied handler.
 *
 * Two designs, same register-save shape:
 *
 *  - kTLBException (the TLB-refill vector body, installed via
 *    SetTLBHandler's three SetVTLBRefillHandler(1/2/3, kTLBException)
 *    calls) saves all 29 general registers to a scratch area
 *    (`hstack`/EEREG below) plus HI/LO/HI1/LO1/SA and the interrupted
 *    EPC, then rewrites its OWN saved EPC to point at `xlaunch` and
 *    `eret`s to it.  Because `eret` clears Status.EXL, execution
 *    resumes at `xlaunch` in *ordinary* mode: a real stack (built
 *    from the tail of the same scratch area) is live, so `xlaunch`
 *    can `jal` the user's `kTLBRefillHandler` as a plain C call.
 *    When that call returns, `xlaunch` issues `syscall -84`: syscall
 *    84 is installed (see tlbfunc.c's InitTLBFunctions) as
 *    `kExitTLBHandler`, which restores everything saved above and
 *    does the real `eret` back to the original interrupted PC.
 *
 *  - kDebugException is the same prologue (save everything, same
 *    scratch area) but does its own EPC self-redirect inline (to a
 *    local label a few instructions further down, not a separate
 *    `xlaunch`-style stub) and dispatches through a 16-entry handler
 *    table, `kDebugHandler[]` (tlbfunc.o's data, indexed by
 *    `(Cause >> 2) & 0x1f`), rather than a single fixed handler.  A
 *    real debug/breakpoint handler is not expected to return; a
 *    `break 0xfffff` right after the dispatch call is the safety net
 *    if one does (see tlbfunc.c's SetDebugHandler for how entries 1-3
 *    of that table double as the same three TLB-refill vector slots
 *    kTLBException itself installs -- whichever of SetTLBHandler/
 *    SetDebugHandler runs last wins those three slots).
 *
 * `hstack`/`EEREG`/`EER00` name the SAME address (0x1000 into this
 * member's .bss) -- three names for the general-register save area,
 * used in each of its three roles (temporary exception stack base,
 * "the register file", "register 0's slot").  EER04..EER27 name the
 * 24 middle slots (a0-a3/t0-t7/s0-s7/t8-t9/k0-k1) uniformly; the
 * other eight (zero/at/v0/v1/gp/sp/fp/ra) get their usual names.  The
 * leading 0x1000 (4096) bytes of .bss before EER00 have no symbol
 * referencing them anywhere in the reference object -- reserved for
 * something outside this compilation unit (most likely the fixed,
 * hardware-addressed exception-vector page itself, given this
 * member's whole purpose), reproduced as an unused `.space` since
 * nothing here explains what it holds.
 *
 * Reversed from DTL-S12010 libkernl.a(tlbtrap.o); built with
 * 2.9-ee-990721 (make kernl-check).
 */

	.set	noat
	.set	noreorder

/* ------------------------------------------------------------------ *
 *  Register/state scratch area (.bss)					*
 * ------------------------------------------------------------------ */
	.bss
	.align	6
	.space	0x1000		/* unaccounted for; see file header */

hstack:
EEREG:
EER00:	.space	16		/* $0 -- never saved/restored, slot unused */
EERAT:	.space	16		/* $1 */
EERV0:	.space	16		/* $2 */
EERV1:	.space	16		/* $3 */
EER04:	.space	16		/* $4  a0 */
EER05:	.space	16		/* $5  a1 */
EER06:	.space	16		/* $6  a2 */
EER07:	.space	16		/* $7  a3 */
EER08:	.space	16		/* $8  t0 */
EER09:	.space	16		/* $9  t1 */
EER10:	.space	16		/* $10 t2 */
EER11:	.space	16		/* $11 t3 */
EER12:	.space	16		/* $12 t4 */
EER13:	.space	16		/* $13 t5 */
EER14:	.space	16		/* $14 t6 */
EER15:	.space	16		/* $15 t7 */
EER16:	.space	16		/* $16 s0 */
EER17:	.space	16		/* $17 s1 */
EER18:	.space	16		/* $18 s2 */
EER19:	.space	16		/* $19 s3 */
EER20:	.space	16		/* $20 s4 */
EER21:	.space	16		/* $21 s5 */
EER22:	.space	16		/* $22 s6 */
EER23:	.space	16		/* $23 s7 */
EER24:	.space	16		/* $24 t8 */
EER25:	.space	16		/* $25 t9 */
EER26:	.space	16		/* $26 k0 -- never saved/restored, slot unused */
EER27:	.space	16		/* $27 k1 -- never saved/restored, slot unused */
EERGP:	.space	16		/* $28 gp */
EERSP:	.space	16		/* $29 sp */
EERFP:	.space	16		/* $30 s8/fp */
EERRA:	.space	16		/* $31 ra */

EERH0:	.space	8		/* HI */
EERH1:	.space	8		/* HI1 */
EERL0:	.space	8		/* LO */
EERL1:	.space	8		/* LO1 */
EERSA:	.space	8		/* SA */
EEEPC:	.space	4		/* the interrupted EPC */

/* ------------------------------------------------------------------ *
 *  kTLBException -- TLB-refill exception vector body			*
 * ------------------------------------------------------------------ */
	.text
	.align	6
	.globl	kTLBException
	.ent	kTLBException
kTLBException:
	lui	$26, %hi(hstack)
	addiu	$26, $26, %lo(hstack)
	sq	$1,  16($26)
	sq	$2,  32($26)
	sq	$3,  48($26)
	sq	$4,  64($26)
	sq	$5,  80($26)
	sq	$6,  96($26)
	sq	$7,  112($26)
	sq	$8,  128($26)
	sq	$9,  144($26)
	sq	$10, 160($26)
	sq	$11, 176($26)
	sq	$12, 192($26)
	sq	$13, 208($26)
	sq	$14, 224($26)
	sq	$15, 240($26)
	sq	$16, 256($26)
	sq	$17, 272($26)
	sq	$18, 288($26)
	sq	$19, 304($26)
	sq	$20, 320($26)
	sq	$21, 336($26)
	sq	$22, 352($26)
	sq	$23, 368($26)
	sq	$24, 384($26)
	sq	$25, 400($26)
	sq	$28, 448($26)
	sq	$29, 464($26)
	sq	$30, 480($26)
	sq	$31, 496($26)
	mfhi	$2
	lui	$1, %hi(EERH0)
	sd	$2, %lo(EERH0)($1)
	mfhi1	$2
	lui	$1, %hi(EERH1)
	sd	$2, %lo(EERH1)($1)
	mflo	$2
	lui	$1, %hi(EERL0)
	sd	$2, %lo(EERL0)($1)
	mflo1	$2
	lui	$1, %hi(EERL1)
	sd	$2, %lo(EERL1)($1)
	mfsa	$2
	lui	$1, %hi(EERSA)
	sd	$2, %lo(EERSA)($1)
	mfc0	$4, $12			/* Status */
	mfc0	$5, $13			/* Cause */
	mfc0	$6, $14			/* EPC */
	mfc0	$7, $8			/* BadVAddr */
	lui	$8, %hi(hstack)
	addiu	$8, $8, %lo(hstack)
	lui	$1, %hi(EEEPC)
	sw	$6, %lo(EEEPC)($1)
	lui	$1, %hi(xlaunch)
	addiu	$1, $1, %lo(xlaunch)
	mtc0	$1, $14			/* EPC = xlaunch */
	sync.p
	mfc0	$1, $12			/* Status */
	li	$2, -2
	and	$1, $1, $2		/* clear EXL */
	mtc0	$1, $12
	sync.p
	eret
	.end	kTLBException

/* Relocatable launch stub: not `.ent`-wrapped like the real functions
 * around it (SCE's own object types it OBJECT, not FUNC -- confirmed
 * from the reference's symbol table), because its whole point is to
 * be a small fixed byte template, not a normal callable routine. */
	.align	6
	.globl	xlaunch
	.type	xlaunch, @object
xlaunch:
	lui	$1, %hi(kTLBRefillHandler)
	lw	$1, %lo(kTLBRefillHandler)($1)
	lui	$29, %hi(hstack)
	jalr	$1
	addiu	$29, $29, %lo(hstack)
	li	$3, -84			/* kExitTLBHandler */
	syscall
	nop

/* ------------------------------------------------------------------ *
 *  kExitTLBHandler -- the real "return from TLB exception" body,	*
 *  reached only via syscall -84 (see xlaunch above); reverses	*
 *  kTLBException's save.						*
 * ------------------------------------------------------------------ */
	.align	6
	.globl	kExitTLBHandler
	.ent	kExitTLBHandler
kExitTLBHandler:
	mfc0	$1, $12
	li	$26, -28
	and	$1, $1, $26
	mtc0	$1, $12
	sync.p
	lui	$2, %hi(EEEPC)
	lw	$2, %lo(EEEPC)($2)
	mtc0	$2, $14
	sync.p
	lui	$2, %hi(EERH0)
	ld	$2, %lo(EERH0)($2)
	mthi	$2
	lui	$2, %hi(EERH1)
	ld	$2, %lo(EERH1)($2)
	mthi1	$2
	lui	$2, %hi(EERL0)
	ld	$2, %lo(EERL0)($2)
	mtlo	$2
	lui	$2, %hi(EERL1)
	ld	$2, %lo(EERL1)($2)
	mtlo1	$2
	lui	$2, %hi(EERSA)
	ld	$2, %lo(EERSA)($2)
	mtsa	$2
	sync.p
	lui	$26, %hi(hstack)
	addiu	$26, $26, %lo(hstack)
	lq	$1,  16($26)
	lq	$2,  32($26)
	lq	$3,  48($26)
	lq	$4,  64($26)
	lq	$5,  80($26)
	lq	$6,  96($26)
	lq	$7,  112($26)
	lq	$8,  128($26)
	lq	$9,  144($26)
	lq	$10, 160($26)
	lq	$11, 176($26)
	lq	$12, 192($26)
	lq	$13, 208($26)
	lq	$14, 224($26)
	lq	$15, 240($26)
	lq	$16, 256($26)
	lq	$17, 272($26)
	lq	$18, 288($26)
	lq	$19, 304($26)
	lq	$20, 320($26)
	lq	$21, 336($26)
	lq	$22, 352($26)
	lq	$23, 368($26)
	lq	$24, 384($26)
	lq	$25, 400($26)
	lq	$28, 448($26)
	lq	$29, 464($26)
	lq	$30, 480($26)
	lq	$31, 496($26)
	mfc0	$26, $12
	ori	$26, $26, 0x13
	mtc0	$26, $12
	sync.p
	eret
	.end	kExitTLBHandler

/* ------------------------------------------------------------------ *
 *  kDebugException -- debug exception vector body			*
 * ------------------------------------------------------------------ */
	.align	6
	.globl	kDebugException
	.ent	kDebugException
kDebugException:
	lui	$26, %hi(hstack)
	addiu	$26, $26, %lo(hstack)
	sq	$1,  16($26)
	sq	$2,  32($26)
	sq	$3,  48($26)
	sq	$4,  64($26)
	sq	$5,  80($26)
	sq	$6,  96($26)
	sq	$7,  112($26)
	sq	$8,  128($26)
	sq	$9,  144($26)
	sq	$10, 160($26)
	sq	$11, 176($26)
	sq	$12, 192($26)
	sq	$13, 208($26)
	sq	$14, 224($26)
	sq	$15, 240($26)
	sq	$16, 256($26)
	sq	$17, 272($26)
	sq	$18, 288($26)
	sq	$19, 304($26)
	sq	$20, 320($26)
	sq	$21, 336($26)
	sq	$22, 352($26)
	sq	$23, 368($26)
	sq	$24, 384($26)
	sq	$25, 400($26)
	sq	$28, 448($26)
	sq	$29, 464($26)
	sq	$30, 480($26)
	sq	$31, 496($26)
	mfhi	$2
	lui	$1, %hi(EERH0)
	sd	$2, %lo(EERH0)($1)
	mfhi1	$2
	lui	$1, %hi(EERH1)
	sd	$2, %lo(EERH1)($1)
	mflo	$2
	lui	$1, %hi(EERL0)
	sd	$2, %lo(EERL0)($1)
	mflo1	$2
	lui	$1, %hi(EERL1)
	sd	$2, %lo(EERL1)($1)
	mfsa	$2
	lui	$1, %hi(EERSA)
	sd	$2, %lo(EERSA)($1)
	mfc0	$4, $12			/* Status */
	mfc0	$5, $13			/* Cause */
	mfc0	$6, $14			/* EPC */
	mfc0	$7, $8			/* BadVAddr */
	mfc0	$8, $23			/* (undocumented cop0 reg; reproduced as observed) */
	lui	$9, %hi(hstack)
	addiu	$9, $9, %lo(hstack)
	lui	$1, %hi(1f)
	addiu	$1, $1, %lo(1f)
	mtc0	$1, $14			/* EPC = 1f, below; unlike kTLBException,
					 * this handler is not expected to
					 * resume the interrupted code, so
					 * (unlike kTLBException) EPC is never
					 * saved to EEEPC here -- confirmed:
					 * the reference never stores it. */
	sync.p
	mfc0	$1, $12			/* Status */
	li	$2, -2
	and	$1, $1, $2		/* clear EXL */
	mtc0	$1, $12
	sync.p
	eret
1:
	andi	$2, $5, 0x7c		/* (Cause & 0x7c) -- 5-bit cause*4 index */
	lui	$1, %hi(kDebugHandler)
	addu	$1, $1, $2
	lw	$1, %lo(kDebugHandler)($1)
	lui	$29, %hi(hstack)
	jalr	$1
	addiu	$29, $29, %lo(hstack)
	break	0xfffff			/* the handler should never return */
	.end	kDebugException
