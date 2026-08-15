# Reconstructing an SCE library

Notes for whoever (or whatever) picks up the next library.  Everything here
came out of reviewing the libpad and libcdvd reconstructions on 2026-08-15,
where 13 functions were wrong.  Almost every one of them was the same kind of
mistake, which is why this document exists.

Part 1 is the method.  Part 2 is the list of fixes still outstanding in
`ee/src/lib/pad/` and `ee/src/lib/cdvd/`, each keyed to the rule it broke.


## Part 1 — method

### 1. Never read the SDK's own library sources

The installed SDK ships them under `/usr/local/sce/ee/src/lib/`.  Do not open
them.  The whole point of freesce is a clean reimplementation derived from the
shipped binaries, so reading Sony's source would taint the result even where
the output looked identical.

Fair game, and needed:

* the reference objects — `/usr/local/sce/ee/lib/*.a`, and `/u/aap/src/scelibs/`
* the public headers under `/usr/local/sce/ee/include/`
* directory listings of the source tree (useful to know what a library is
  made of)

### 2. Build with the freesce toolchain, not ps2dev

    make TOOLCHAIN=sce          # /usr/local/freesce/ee/gcc/bin/ee-gcc, 2.9-ee-991111-01

This matters more than it looks.  The reference objects were built by a gcc 2.x
(they carry the `gcc2_compiled.` / `__gnu_compiled_c` markers), and the freesce
toolchain is a 2.9-era EE gcc — so a `TOOLCHAIN=sce` build can be diffed against
the original instruction for instruction.  A ps2dev build never can:

| | freesce ee-gcc 2.9 | ps2dev gcc 15.2 |
|---|---|---|
| ABI | eabi64, `e_flags 0x20924001` | n32, cpic, `e_flags 0x20920025` |
| `long` | 64 bits | 32 bits |
| `.data` order | source order | initialised scalars after the zeroed arrays |
| inlining | almost none | statics folded away, `.isra` clones, sibling calls |
| aliasing / UB | not analysed | exploited at `-O2` |

The last two rows are the killer: gcc 15 rewrites the code enough that you
cannot tell "the reconstruction is wrong" from "the compiler restructured it".
`libcdvd`'s two non-terminating bind loops in `rdychk.c` were collapsed to a
single `blez v0, loop` in the gcc 15 build — the bug was *invisible* there and
obvious in the reference.

The check, on any object you produce:

    readelf -h lib/x.o | grep -i flags       # want 0x20924001, eabi64, no cpic

If you see `0x20920025` / `abi2` / `cpic`, you built it with ps2dev.

Two flag details the reference objects imply:

* **`-mno-abicalls`** — the 2.9 driver defaults to cpic, and `ld` refuses to mix
  cpic with the non-cpic program objects.
* **`-G0`** — without it the 2.9 driver's default `-G8` scatters every
  `<= 8`-byte global into `.sdata`/`.sbss`, while the SDK objects keep
  everything in `.data`/`.bss`.  The Makefile currently only applies `-G0` to
  `cdvd%` under `TOOLCHAIN=sce`; it belongs in the shared `CFLAGS`.  Compare
  `objdump -h` on both sides and there should be no `.sdata`/`.sbss` at all.

### 3. Read `objdump -d -r`, never a bare disassembly

    objdump -d -r x.o        # disassembly with relocations interleaved
    objdump -t x.o           # symbols incl. statics, with sizes
    objdump -s -j .rodata x.o
    objdump -h x.o           # section sizes — this is how you size a buffer

Without `-r` every `lui`/`addiu` symbol reference and every external `jal`
renders as offset 0, so `jal DIntr` shows as `jal 0 <WaitDma>` and looks like
infinite recursion.  Host binutils (2.44) read these `elf32-tradlittlemips`
objects fine; nothing needs to run on a PS2 to do this work.

### 4. The delay slot is where the bugs are

Every one of the seven worst bugs found in libpad/libcdvd was a delay-slot
misreading.  Three separate rules, all of which bit:

**4a. Branch-likely nullifies its delay slot when the branch is not taken.**
`beql`, `bnel`, `beqzl`, `bnezl`, `bgezl`, `bltzl`, `blezl`, `bgtzl` — the slot
belongs to the *taken* path only.

    314:  beql  a3,v0,31c        # v0 == 1
    318:  sw    zero,16(s1)      # isInit = 0   -- ONLY when a3 == 1

reads as `if (result == 1) isInit = 0;`, not an unconditional store.  Before
trusting any reconstruction, grep the reference for likely branches and check
each one:

    objdump -d -r x.o | grep -E '\b(beql|bnel|beqzl|bnezl|bgezl|bltzl|blezl|bgtzl)\b'

**4b. A plain branch always executes its slot — including on the fall-through
path.**  So a register the comparison appeared to use may already have been
overwritten by the time you reach the code that uses it.

    1014:  bne   a2,v0,1028      # verb != 0xfe
    1018:  li    a2,-1           # runs on BOTH paths
    ...
    102c:  slt   v1,a2,a1        # this is (-1 < ver1), not (verb < ver1)

**4c. The value a branch tests is often loaded in the *previous* branch's
slot,** not by the instruction above the test.

    a0c:  bgezl v0,a5c           # bind returned >= 0
    a10:  lw    v0,36(s0)        #   ... load the client's serve pointer
    ...
    a5c:  beqz  v0,9d0           # tests serve, NOT the return value

Reading that `beqz` as a test on `sceSifBindRpc`'s return value is what made
both of `rdychk.c`'s bind loops spin forever — a successful bind returns 0.

### 5. Idioms worth recognising

| Pattern | Means |
|---|---|
| `sll v0,v0,1` then `lhu v0,N(v1)` | index scale for a `uint16_t` table, not the result |
| `slt`/`movn`/`sra v0,v0,8` | gcc 2.x expanding a signed `/ 256` |
| `lui v0,0xffff; ori v0,v0,0xffff` | the constant is `0xffffffff`, not `0xffff` |
| `sb` vs `sw` on the same buffer | tells you whether that field is a byte or a word |
| `ld`/`or`/`sd` | a bitfield assignment; a lone `sd` is a whole-register store |
| `ldl`/`ldr`/`sdl`/`sdr` in a loop | inlined `memcpy` — count the iterations for the size |
| `movz v0,zero,v1` after `nor v1,zero,v0` | `if (~r == 0) return 0;` |
| `mult1` | the R5900's second multiplier; nothing semantic |

Data and rodata settle what the code leaves ambiguous.  libpad's
`PadStateStr` decodes cleanly from eight relocations into `.rodata`; libcdvd's
`_sceCd_cbLoop` format string turns out to be one 36-character literal spanning
two apparent strings, which is why it takes two arguments.

### 6. Size objects from the symbol table, not from a guess

    objdump -t x.o | sort            # addresses reveal the gaps

libpad's `buffer` looked like 576 bytes; the `.bss` layout says
`buffer @0x240`, `Cb_Gp @0x2c0`, section size `0x2c4` — so it is 128.
Likewise `_sceCd_rd_intr_data` has symbol size `0x90` (144, which is what every
writeback passes) even though the next symbol starts `0xc0` later; the rest is
alignment padding.

### 7. Type shared buffers so the accesses match

`_sceCd_ncmdsdata` is declared `uint8_t[0x1000]` because most fields are bytes.
`cdvd004.c` then wrote `_sceCd_ncmdsdata[nwords] = w` for the chain words — a
byte store where the object has `sw`.  If a buffer is accessed both ways, cast
at the site (`*(uint32_t *)(buf + n)`) and let the object tell you which is
which.

### 8. Reproduce ordering around DMA and caches

`SyncDCache` writes back and invalidates.  Anything the IOP will read has to be
written *before* the flush, and gcc 2.x could not reorder a store across the
call — so if the object stores then flushes, that is the source order and it is
load-bearing.  libpad's `_send_to_iop` flushes the actuator block and then
writes `dma->frame`, leaving the new count dirty in a line that was just
written back.

### 9. What byte-exactness you can expect

Byte-exactness is a property of the *artifact*, not of the project.  Decide
which of the three classes a thing belongs to before you decide what "done"
means for it, because getting this wrong in the permissive direction is how
broken output gets signed off.

**Class A — no codegen freedom at all.**  Hand-written `.s`, `.data`,
`.rodata`, symbol tables.  The reference fully determines the answer, so
byte-identical is the acceptance criterion and anything less is a bug.
`libpad_entry.o` and `libcdvd_entry.o` both come out identical, relocations
included.

**Class B — structural file formats.**  ELF headers and section tables,
archives, `.ilb` import libraries, export/import stubs, `.irx` geometry.  No
compiler is involved *at all*: there is exactly one right answer for where a
byte goes, and the reference is sitting there giving it.  Treat this like
class A.  `ioplibgen`'s export stub is byte-identical to SCE's shipped
`cdstreament.o` on the first try, which is what this class should look like.
The 2026-08-15 `iopfixup` bug — relocation tables laid out inside the LOAD
segment — happened because this class got filed under class C and "the
`.iopmod` fields match" was accepted as done.

**Class C — compiled C.**  Real codegen freedom: register allocation,
scheduling, delay-slot filling.  Even the right gcc with the right flags will
not reliably match SCE's build.  Aim for semantic equivalence and compare the
*sequence of hardware register accesses* and the sequence of external calls
instead.

So "we can't get exact binary matches in principle" is true of class C only,
and it is not a reason to relax the standard for A or B.

### 9a. A check that has never failed is not evidence

Every acceptance check gets calibrated before it is believed.  Three
questions, all cheap, all mandatory:

**Does it pass on the reference?**  If the invariant does not hold for the
original artifact, it is your invariant and not the format's, and you are
about to "fix" correct output.

**Have you watched it fail?**  Break the good artifact on purpose, once per
invariant, and confirm each break is rejected.  If you cannot produce a
failing case you do not have a check, you have a description.  This is
mechanised for the IOP module writer:

    python3 iop/tools/irxcheck.py --selftest <known-good.irx>   # 9 mutations
    make check-irx                          # selftest, corpus, our own output

**How many references does it pass on?**  One reference cannot separate two
formulas that agree on it.  `irxcheck` and `iopfixup` were both calibrated
against a single SCE module, `cdstream.irx`, and both passed.  Run over the 58
modules SCE ships in `/usr/local/sce/iop/modules`, the checker failed on all
58, and three `.iopmod` formulas turned out to be properties of that one file:
`gp` is the small-area start + `0x7ff0`, not `.data + 0x8000` (the two agree
only when `.data` is 0x10 bytes and the small area follows it); `bss_size` is
the raw span, not the span rounded up to 8 (48 of the 59 spans are already
8-aligned); `modinfo` points at wherever the `Module` symbol landed, not at the
start of `.data` (true of only 31 of 59).  Before believing a derived formula,
count how many independent artifacts distinguish it from the alternative you
did not write down — and prefer a corpus you did not choose.  A second module
you built yourself to look like the first (`iop/tools/tests/tinymod.c`, here)
adds nothing: it reproduces the same coincidences.

A fourth question applies whenever the check and the thing being checked were
written together:

**Could this check fail if the tool were wrong about the world, or only if
the tool contradicted itself?**  `irxcheck` originally derived every
expectation from `sh_addr`, and `iopfixup` wrote `sh_addr` from the same
layout table it used for `modinfo_ptr` and `gp`.  It passed, with exit 0, on
a module whose loaded image had 0xb90 bytes of relocation table spliced
through the middle.  A checker that shares the tool's model can only detect
internal inconsistency.  Anchor at least one assertion in something the tool
did not author — the reference file, or the raw bytes as a third party reads
them (`readelf -l`, not your own parser).

### 9b. Report the comparison, not the conclusion

"Validated", "identical", "structurally identical" are not results.  A result
names the file compared against, the fields compared, and the command that
produced the diff — so the next reader can rerun it instead of trusting it.
Both bad `iopfixup` sign-offs were literally true about what had been
measured (four `.iopmod` fields; the section table) and false about what makes
a module load.  A strong global word attached to a narrow measurement is the
tell; when you catch yourself writing one, write down the measurement instead.

### 10. Before calling a library done

- [ ] Every archive member accounted for.  Missing members are fine if they are
      empty in the original — check with `size x.o`, don't assume.  (libcdvd's
      42 absent `cdvd0NN.o` really are empty translation units.)
- [ ] Symbol-level diff per member: names, section, and size, statics included.
      A missing static usually means a whole branch was dropped; an extra one
      usually means a refactor that needs justifying.
- [ ] `.data` and `.rodata` byte-compared against the reference.
- [ ] Every likely branch in the reference checked against the reconstruction
      (rule 4a).
- [ ] Every RPC call site checked argument by argument: function number, send
      buffer, send size, receive buffer, receive size, end function, end
      argument.  These are all immediates or relocations and are trivially
      verifiable — and this is the part the reconstruction usually gets right,
      so a mismatch is a strong signal.
- [ ] `readelf -h` shows `0x20924001` on every object.
- [ ] No `.sdata`/`.sbss` where the reference has none.
- [ ] Comments in the source actually describe what the object does.  Three of
      the libpad bugs had a comment asserting the opposite of the object
      ("the original clears both unconditionally" — it does not), which is
      worse than no comment, because it stops the next reader from checking.
- [ ] Every acceptance check used to sign this off has been run against the
      reference *and* observed to fail (rule 9a).  No check is trusted on a
      green run alone, and no formula is trusted on one reference — run it
      over every SCE-built artifact of that kind on the machine.
- [ ] The claim written in the notes names the file, the fields and the
      command (rule 9b) — not "matches" or "validated".


## Part 2 — outstanding fixes

All items below were fixed and independently re-verified against the
reference objects by the 2026-08-15 review (it re-ran every check,
including the fidelity batch); the checkboxes are ticked to match.

Ordered by severity.  Line numbers are as of 2026-08-15.

### libcdvd — breaks at runtime

- [x] **`cdvd000.c:240`, `_sceCd_cd_callback` — branch inverted.**  Rule 4.
      The object is `bne v1,a1,0xb0` with `a1 = 11`: func number **11** takes
      the short path, **everything else** signals the semaphores.

          /* object */                       /* current */
          if (num == 11) {                   if (num != 11) {
                  num = 0;                           num = 0;
                  c_cb_sem = 0;                      c_cb_sem = 0;
                  return;                            return;
          }                                  }
          iSignalSema(ncmd_semid);           iSignalSema(ncmd_semid);
          ...                                ...

- [x] **`cdvd000.c:316-317,323-324`, `_sceCd_cd_read_intr` — destination missing
      `+ i`.**  Both unaligned-chunk loops index the source but not the
      destination; the object recomputes `addu a0,t1,a2` every iteration.
      Should be `*(uint8_t *)((r[2] | 0x20000000) + i)` and
      `*(uint8_t *)(r[2] + i)`, and the same for `r[3]`.
      Also declare `r` as `volatile int *`: as `uint32_t *` the `r[0] > 0`
      guard and the loop bound compile unsigned, where the object has `blez`
      and `slt`.

- [x] **`rdychk.c:56,85` — both bind loops never terminate.**  Rule 4c.  The
      `== 0` test belongs to the client's `serve` pointer (loaded in the
      `bgezl` delay slot), not to `sceSifBindRpc`'s return value, which is 0 on
      success.  gcc 15 hides this by collapsing the loop to `blez v0, loop`;
      build with `TOOLCHAIN=sce` and it is plain.

- [x] **`cdvd004.c:30-46`, `sceCdReadChain` — word accesses compiled as byte
      accesses.**  Rule 7.  `_sceCd_ncmdsdata[nwords] = w`,
      `addr = _sceCd_ncmdsdata[i + 1]` and `_sceCd_ncmdsdata[i] * sector_size`
      all need `*(uint32_t *)` casts; the object uses `sw`/`lw`.
      Separately, four terminator constants are truncated — the `read_tag[0]`
      guard at line 30 and the three end-of-chain words at 44-46 are `0xffff`
      where the object materialises `0xffffffff` with `lui`+`ori`.

### libcdvd — wrong result

- [x] **`cdvd000.c:779-792`, `sceCdDiskReady` — missing the retry loop.**  The
      object keeps a counter in `s1` and rebinds up to **17** times, with a
      delay, while the server pointer is still 0; only then does it signal the
      semaphore and fall back to `sceCdDiskReady_old`.  Because the pointer is
      filled in asynchronously it is nearly always 0 on the first pass, so as
      written the rcmd path is never used.  The tell is `slti v0,s1,17` sitting
      in the delay slot of the `beqz` that appears to test the server pointer
      (rule 4b).

- [x] **`cdvd009.c:33-39`, `sceCdGetToc` — copy sizes swapped.**
      `_sceCd_ncmdrdata[4] != 0` copies **2048 then 16**; `== 0` copies **1024**.

- [x] **`cdvd000.c:686-695`, `sceCdInit` — version gate wrong in all three
      arms.**  Rule 4b.

          /* object */
          if      (verb == 0xff)   ;                 /* nothing at all */
          else if (verb == 0xfe)   SCE_CD_debug = 1; /* stores s0, which is 1 */
          else if (ver1 / 256 < 2) s0 = 2;
          else if (ver2 / 256 < 2) s0 = 2;

      The comparison is not against `verb`: `li a2,-1` in the `bne` delay slot
      always executes, so `slt`+`movn`+`sra 8` is just a signed divide by 256
      (rule 5).

### libpad — wrong result

- [x] **`libpad.c:630`, `scePadInfoMode` / `InfoModeCurExID`.**  Rule 5.  The
      `sll v0,v0,1` scales `p[0x69]` into a halfword index; the value comes from
      the `lhu v0,80(v1)` that the `InfoModeIdTable` path shares.
      Should be `*(uint16_t *)(p + 0x50 + p[0x69] * 2)`, not `p[0x69] << 1`.

- [x] **`libpad.c:575`, `scePadInfoAct` — fourth case is the wrong constant.**
      The object switches over 1, 2, 3, 4.  Term 4 is `InfoActCurr` and yields
      `p[0x33 + actno*4]`; `InfoActSign` is 5 and falls through to `return 0`.
      Currently term 4 returns 0 and term 5 returns the byte.

- [x] **`libpad.c:600-608`, `scePadInfoComb` — missing the `offs == -1` case.**
      Four cases in the object (`beqzl` / `bgtz` / `beq s0,a0` with `a0 = -1`):
      `-1 → p[0x40 + listno*4]`, `0 → 0x41`, `1 → 0x42`, `2 → 0x43`.

- [x] **`libpad.c:342-344`, `_send_to_iop` — flush ordering.**  Rule 8.  The
      object stores `dma->frame` at `0x3d8`, one instruction before the
      `jal SyncDCache` at `0x3dc`.  Swap them back.

- [x] **`libpad.c:318`, `scePadEnd` — `isInit` cleared unconditionally.**
      Rule 4a: `beql a3,v0,0x31c` with `sw zero,16(s1)` in the slot, so
      `isInit = 0` only when the RPC result is 1.  `FlushRate = 0` *is*
      unconditional.  Fix the comment too.

- [x] **`libpad.c:424`, `scePadPortClose` — `open` cleared unconditionally.**
      Same shape: `bgezl v0,0x6e0` with `sw zero,0(s1)` in the slot, so the flag
      is cleared only when the RPC succeeded.  Fix the comment too.

### Fidelity — worth doing, nothing breaks

libpad:

- [x] Every caller that passes `scePadGetDmaStr` a 128-byte stack buffer then
      reads back through `p`, the live DMA buffer.  The object reads the
      snapshot (`lbu v1,112(sp)`, `lw a2,96(sp)`), which is the whole reason
      the snapshot is taken.  Affects `scePadRead`, `scePadGetState`,
      `scePadInfoAct`, `scePadInfoComb`, `scePadInfoMode`,
      `scePadInfoPressMode`, `scePadGetButtonMask`, `scePadSetActDirect`.
- [x] `libpad.c:194` — `buffer` is 128 bytes, not 576 (rule 6).
- [x] `libpad.c:206` — `pad_bind` tests the server pointer before the first
      bind; the object binds unconditionally, then spins `0x10000` and rebinds
      while the pointer is 0.  After `scePadEnd` + `scePadInit` the current code
      skips the rebind entirely.
- [x] `libpad.c:441` — the two frame counts are `uint32_t`, so the comparison
      compiles `sltu`; the object has `slt`.
- [x] `libpad.c:349` — `ps->dmaid` is stored unconditionally; the object stores
      it only when `sceSifSetDma` returned non-zero.
- [x] `libpad.c:250` — the comment says `scePadInit2` clears five of the eight
      slot heads.  It clears all eight: four iterations, two ports each.

libcdvd:

- [x] `cdvd000.c:444` — `sceCdLayerSearchFile` stores the constant `1` in
      `ncmd_sema_keep_cmd`, not `layer`.
- [x] `cdvd000.c:439` — that function has no "Ncmd fail sema" diagnostic; the
      object branches straight to `return 0`.  (`_sceCd_ncmd_prechk` does have
      one.)
- [x] `cdvd000.c:198` — `cd_delay()` spins `0x10000`; every delay loop in
      `cdvd000.o` is `lui v0,0x10`, i.e. `0x100000`.  `rdychk.c` has it right.
- [x] `cdvd000.c:270` — the `_sceCd_cbLoop` format string is one 36-character
      literal, `"sceCdCbfunc= %d sceCdCbfunc_num= %d\n"`.  Both arguments are
      deliberate.
- [x] `cdvd000.c:266` — the object also clears `sceCdPoffCbfunc_num` alongside
      `cb_thid`, in the `ExitDeleteThread` delay slot.
- [x] `cdvd009.c` — `sceCdGetToc` reads `_sceCd_ncmdrdata[0]` and `[4]`
      *cached*; it is the one place in the library that skips the `0x20000000`
      alias.
- [x] `rdychk.c:26` — `SCE_CD_debug` is file-static here; the original bullet
      claimed it merges with `cdvd000`'s global, but the reference rdychk.o's
      symbol table shows a LOCAL bss symbol, so file-static MATCHES the object.
      Kept as-is; still open with aap only as a policy question.
- [x] `cdvd048.c:131` — the `mode == 0` path returns before the "Read Ended"
      print; the object falls through and prints it, with the last iteration's
      `rhi` rather than `rc`.  (`cdvd047` does return early, correctly.)
- [x] `cdvd000.c:153` — `_sceCd_rd_intr_data` is declared `[0xc0]`; the symbol
      is `0x90` (144), which is what every writeback passes.
- [x] `cdvd000.c:114-118` — the comment claims the `.data` block is
      byte-identical to the original's.  True for `TOOLCHAIN=sce`; gcc 15 emits
      the initialised scalars after the zeroed arrays, so the ps2dev `.data` is
      a permutation.  Nothing references those objects by offset.

### Build state

- [x] `lib/libpad.a` and `lib/libcdvd.a` were produced by different toolchains
      (`0x20924001` eabi64 vs `0x20920025` n32) and cannot link together.
      Rebuild both with `make TOOLCHAIN=sce`.
- [x] Hoist `-G0` out of the `cdvd%` rule into the shared `TOOLCHAIN=sce`
      `CFLAGS`; `libpad.o` currently gets `.sdata`/`.sbss` where the SDK object
      has none.

### Verified clean

Read function for function against the reference, nothing to change:

    libcdvd   cdvd001 002 003 005 006 008 010 011 012 013 014 015 017 018
              020 021 022 023 035 036 037 039 046 047
              libcdvd_entry.o (byte-identical), erxexport
    libpad    everything not listed above
              libpad_entry.o (byte-identical), erxexport
