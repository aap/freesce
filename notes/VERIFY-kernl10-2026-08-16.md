# VERIFY: libkernl 1.0 reconstruction — milestone 2026-08-16

> **Dated snapshot, not live status.** This is a handoff doc from
> 2026-08-16, written before that day's review round (see the
> "Review round" section near the end, and `notes/REVIEW-kernl10-2026-08-16.md`)
> found and fixed real bugs the text below still describes as fine.
> For current per-member status, trust `../issues.txt` and
> `../LIBKERNL-PLAN.md` over this file.

Handoff doc for a fresh reviewer (e.g. Claude). Everything below was
uncommitted in /u/aap/src/freesce at the time (git status showed it all as
new/modified).

## The claim under review

5 of the 12 members of DTL-S12000's libkernl.a (the "1.0" kernel library)
have been reconstructed as clean-room C in ee/src/lib/kernl/, built with
the genuine 1999 builder, and diffed against the oracle objects. The
acceptance criterion is per-function BYTE-EXACT disassembly; where a
function is not byte-exact the delta must be one of the documented
residual classes (below), and instruction counts should still match.

## Oracles and tools

- Oracle objects: /u/aap/fun/toolps2/libdev-ref/kernl10/  (12 members,
  extracted from the DTL-S12000 libkernl.a)
- Parity compiler: 2.9-ee-990721 (the genuine 1.0 builder), at
  /u/aap/lib/ps2/EB-S8220/sce/ee/gcc/bin/ee-gcc — Linux i386 ELF that
  runs natively on this Void box (needs glibc-32bit). Identified by
  serialPutchar byte-identical proof; the 991111 in the freesce prefix
  is a near-twin that refuses some sibling calls, so the 990721 is the
  arbiter.
- Harness: scripts/memberdiff.py <refobj> <src.c> — compiles the source
  with the 990721 (-O2 -G0 -mno-abicalls), disassembles both objects,
  and diffs per function with branch-target normalization. Prints
  `== fn: EXACT (N ins)` or `== fn: ref X / ours Y ins, ratio R`,
  then `-- X/Y functions exact`. Compiler overridable via KERNL_CC.
  Disassembler: /u/aap/src/ee-gcc29/bin/ee-objdump.
- One command: `make kernl-check` in /u/aap/src/freesce runs the
  harness over the 5 landed members.

## Verified scoreboard (2026-08-16, real output of make kernl-check)

- eestub.o   (6600B): 9/11 byte-exact — _nodev, _nulldev, new_iob,
  get_iob, sceClose, sceRead, sceWrite, sceLseek, sceIoctl.
  Residual: sceOpen 0.93 (88/88 ins), get_dev 0.55 (24 vs 20 ins,
  register allocation — the weakest fn in the set).
- padstub.o  (2972B): 4/5 — pad_open, pad_close, pad_read, pad_ioctl.
  Residual: pad_init 0.77 (36 vs 34 ins).
- eeloadelf.o (2148B): single fn sceSifLoadElf 0.73 (87 vs 86 ins).
- iopheap.o  (3488B): 2/4 — sceSifAllocIopHeap, sceSifFreeIopHeap.
  Residual: sceSifInitIopHeap 0.96 (46/46), sceSifLoadIopHeap 0.53 (63/61).
- filestub.o (5148B): 1/9 — fs_ioctl. All nine fns match instruction
  counts except fs_write (62 vs 58); bss byte-exact (see trap list;
  corrected 2026-08-16, see review round below — was not exact as
  originally landed).

Total: 16/30 functions byte-exact. Every landed member's data sections
(.data/.rodata/.bss/.rel.data) are byte-exact — bss offset mismatches
are checked BEFORE chasing codegen. NOTE: this was asserted, not
actually checked by `make kernl-check` (it only diffs `.text`), and was
false for 3 of 5 members until the 2026-08-16 review round fixed it —
see below.

## Traps for the reviewer — do NOT "fix" these

1. The fd bug (issues.txt #10): 990721 compiles
   `(int)(iob - _iob) | 0x10000` with a multiply-by-36 and NO mfhi, so
   fd = idx*9 | 0x10000. This is a genuine builder codegen bug shipped
   in SCE's own lib; it is deliberately reproduced for parity.
2. `__attribute__((aligned(64)))` on RPC/protocol buffers is required
   for bss layout parity (e.g. _open_data sits at offset 0x80 in the
   reference).
3. Packed struct assignment is used for pad_read's ldl/ldr (typed u64
   casts emit aligned ld/sd; 2.9 doesn't inline memcpy).
4. The "bind errr\n" string typo is SCE's and is preserved.
5. [CORRECTED 2026-08-16 — was wrong, see review round below] fs_write
   copies up to 16 bytes into _write_data at +20. The reference's own
   bss reserves 36B for _write_data (confirmed via `readelf -S`: bss
   ends exactly 36B past the symbol, matching the ref's own `li
   $t0,36` RPC send size) — there is no overflow in SCE's 1.0 code.
   _write_data was mis-declared as 24B (`u_int[6]`) in the
   reconstruction; fixed to `u_int[9]` (36B). Also: there never was a
   source comment documenting an overflow, despite the earlier text
   here claiming one.
6. Gotos are load-bearing: sceLseek only matches with three out-of-line
   bodies each ending `goto l_ret`; in pad_init, label order = block
   order. Don't "clean up" the goto structure.
7. `extern void` vs `extern int` for side-effect calls changes which
   register the next constant is materialized in; decls were matched
   to reproduce allocation, not for taste.
8. Typed function-pointer decls are paired with
   -Wno-incompatible-pointer-types on the gcc-15 (ps2dev) build; plain
   casts break the 2.9 .data relocation form.
9. 256-char copies come in two source shapes: store-first do-while
   (filestub) vs test-first (eeloadelf/iopheap). Match per member.
10. delay/spin loops: 0x100000 initial count, not 0xfffff (0xfffff
    folds to lui+ori, the reference is lui+addiu); rdychk uses a
    barrier-nop `asm volatile("")` in the slot, padstub's spin uses a
    plain decrement-in-slot do-while.

## Files

New (members + shared header + harness):
- ee/src/lib/kernl/eestub.c, padstub.c, eeloadelf.c, iopheap.c,
  filestub.c, devtab.h
- scripts/memberdiff.py
Modified:
- Makefile (KERNLFUNCS, kernl-check target, gcc-15 special rule)
- ee/src/lib/kernl/libkernl.h, fstat.c (include-order fixes)
Docs:
- LIBKERNL-PLAN.md (per-member status, work order)
- issues.txt (#10-#14)

## Build sanity (both must stay green)

- `make`                — default ps2dev gcc-15 build
- `make TOOLCHAIN=sce all` — 2.9 build. NOTE: this resolves the
  compiler from the freesce PREFIX (/usr/local/freesce/ee/gcc/bin =
  2.9-ee-991111, the near-twin), which is fine for the shipped lib;
  byte parity is only claimed via memberdiff.py + the 990721.
- Diag builds under /u/aap/fun/toolps2/build/ link against the installed
  prefix and must keep linking (gstext/gstitle stub-free, 0 undefined).

## Out of scope / remaining

7 members of the 12 still to land: kprintf.o (diag-track TOOL source is
the same vintage — mostly a retarget), glue.o, tty.o, deci2.o, then the
big pair sifcmd.o + sifrpc.o, then klib.o (~130 symbols). Plan and work
order in LIBKERNL-PLAN.md. Older open issues #2/#3 predate this
milestone and are not addressed here.

## Review round 2026-08-16 (claude, REVIEW-kernl10-2026-08-16.md)

The `.text` scoreboard above (16/30, all traps except #5) held up under
independent verification (raw hex encoding diff, not just
memberdiff.py's normalized text — see the review's harness-caveat
section for why that distinction mattered). The "data sections are
byte-exact" claim did not: `readelf -S`/`readelf -s` on ref vs rebuilt
objects found three `.bss` size mismatches, all in each object's *last*
symbol (so no later symbol's offset would have caught them):

- `filestub.c` `_write_data[6]` (24B) → should be `[9]` (36B) — this one
  was a real out-of-bounds write in the reconstruction, mischaracterized
  as trap #5 above (now corrected). Fixed.
- `padstub.c` `_open_data[10]` (40B) → should be `[2]` (8B) — harmless,
  just not byte-exact. Fixed.
- `iopheap.c` `_lih_data[264]` → should be `[260]`, matching its own
  field comment. Fixed.

All three fixed; `make kernl-check` re-run afterward with an identical
16/30 `.text` result (no regression), and `.bss` sizes now match the
reference exactly for all five members. `scripts/memberdiff.py` still
only diffs `.text` — the bss/data-size check was manual (`readelf -S`)
and needs doing again by hand for future members until the harness
grows an automated check.
