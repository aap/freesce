# IOP toolchain + SKY naming work — review notes for Claude

aap asked for a review of this session's work (2026-08-15) before anything
is pushed. Everything below is local-only; NOTHING has been pushed.

Note: paths below predate the 2026-08-15 evening reorg that aligned the
tree with the SDK layout (`libfoo/` -> `ee/src/lib/foo/`,
`tools/iop/` -> `iop/tools/`, `include/` -> `ee/include/`,
`lib/` -> `ee/lib/`).

## What was done

### 1. Free IOP toolchain, built from source and validated end-to-end

- Source: ~/othersrc/iop-gcc, branch gcc-2.8.1 (gcc 2.8.1 + binutils
  2.9.1 + SCE's iop-gcc.patch applied, tag iop-990806). Build worktree:
  /tmp/iop-gcc-build (configured + built in-tree).
- Target mipsel-scei-elfl, installed to /usr/local/freesce/iop/gcc
  (SCE's own layout under the freesce prefix).
- Three new commits on gcc-2.8.1, ready for review (git log
  origin/gcc-2.8.1..gcc-2.8.1 in the repo):
  * 574808f host portability: fix obstack.h cast-as-lvalue for modern gcc
  * 30891a1 restore executable bits stripped on import (config scripts,
    ranlib/sanity)
  * b8b3b54 add .gitignore for in-tree build artifacts
- Uncommitted-by-design (build mechanics, not patches): parser mtime
  touches after checkout (c-parse.c/cexp.c/c-gperf.h — modern bison/
  gperf regeneration must be prevented), xgcc copied manually to bin/
  because `make install` dies in the texinfo docs.

### 2. SCE IOP module tooling, reimplemented free (freesce/tools/iop/)

- ioplibgen  — .tbl -> export stub .s / .ilb. Output BYTE-IDENTICAL
  to SCE's shipped cdstreament.s (verified: same filename, assembled,
  cmp clean against SCE's object).
- ioplibld   — .ilb -> import stub .s. Stub format byte-identical to
  SCE-built modules (libcaller 0x41e00000 header + jr $31; li $v0,id
  pairs); only emits imports actually referenced by the module's
  objects (scans objects + -l archives, like SCE's does).
- iopfixup   — relocatable ELF -> loadable .irx: e_type 0xff80,
  .iopmod section {modinfo ptr, entry, gp, text_size, data_size,
  bss_size, version, modname[]}, LOPROC+128 + LOAD phdrs. Layout
  computed by the tool (text@0, rodata, data, sbss, bss, 16-aligned).
- iopcdtorsgen — no-op pass-through (C modules have no ctors; C++
  registration is a documented TODO).
- iop-path-setup — PathDefs emitter.
- make-specs.py — installs the freesce module-link pipeline
  (ioplibld -> as -> ld -dc -r -> iopcdtorsgen -> iopfixup) into the
  gcc-lib specs. Installed at /usr/local/freesce/iop/gcc/lib/gcc-lib/
  mipsel-scei-elfl/2.8.1/specs (original kept as specs.orig).
- freesce/iop/crt0.c (start->main, __main, exit/_exit->Exit), built
  to iop/gcc/mipsel-scei-elfl/lib/crt0.o.

### 3. Validation (all run with real tool output)

- cdstream.irx (aap's reversed GTA3/re3 module, /u/aap/src/regta/iop)
  builds end-to-end through the driver:
  iop-gcc -nostdlib -e start -G0 ... cdstream.o cdstreament.s
    -ilb=cdvdman.ilb
  vs the SCE-built reference cdstream.irx:
  e_type 0xff80 + e_flags 0x1 match; .iopmod data_size 0x1d0,
  bss_size 0x250, version 0x0101, name "cdvd_stream" IDENTICAL;
  modinfo/entry self-consistent with the layout. .text differs
  (different gcc codegen than the 2021 build) — expected.
- Cross-checked against ps2sdk (~/othersrc/ps2sdk): their udnl/
  loadcore independently define the same .iopmod struct, irx.h the
  same magics + jr/li stub words, and srxfixup = an iopfixup
  reimplementation with the same CLI (--rb --irx1). All format
  derivations are therefore confirmed, not just inferred.
- Old objdump rejected one intermediate irx (duplicate NULL section
  header in my section table) — fixed in iopfixup (skip the input's
  null section), verified objdump parses the result.

### 4. EE/SKY naming brought in line with the original toolchain

- ee-run  = the SKY simulator runner (sim/mips/run from the sky tree).
  Installed as /usr/local/freesce/bin/ee-run; "sky" kept as a
  symlink alias. Regression suite (t1-t4) passes under it.
- sky.ld + r5900.ld installed to /usr/local/freesce/ee/lib/ (copies
  from libgloss/mips, the same source SCE shipped).
- libidt.a built (libgloss/mips with ee-gcc) and installed — the IDT
  monitor lib sky.ld's GROUP(-lc -lidt -lgcc) references. Full
  original flow validated: libgloss crt0.o + sky.ld + libidt.a +
  newlib links and runs rc=0 under ee-run.
- build-sdk.sh updated: installs ee-run (sky alias), the .ld scripts,
  and a new build_libgloss() stage. NOTE: its default EE_GCC_REPO
  still points at github.com/GirianSeed/ee-gcc — will change to
  aap's repos before any push (see plan).

### 4b. ee-gdb built and working (late addition)

- gdb 4.17-sky-990430 built from the sky tree (build/gdb/), installed
  as /usr/local/freesce/bin/ee-gdb. It IS "sky + gdb": the SKY sim
  compiled in (193 sim_* symbols), including SCE's VU/VIF fifo
  breakpoint support (sim/mips/sky-gdb.c).
- Two host fixes committed as ed8ee398 on 2.9-sky-990430:
  gdb/jv-lang.c (remove static on dynamics_objfile — jv-lang.h
  declares it extern) and include/obstack.h (shared include dir,
  cast-as-lvalue, more sites than the gcc trees incl.
  obstack_1grow_fast).
- Usage quirk: the sim target loads ONLY via the explicit `load`
  command — `target sim; load; run`. Without load: "No program
  loaded." (gdbsim_load is only reachable via to_load).
- Verified: breakpoints/registers/disassembly on a sky.ld-linked ELF.
  Caveat: the 1998 heuristic prologue parser warns on some stripped
  ELFs (cosmetic).

### 5. Design plan (no code yet)

/u/aap/src/freesce/.hermes/plans/2026-08-15_134500-freesce-from-scratch.md
— inventory of everything /usr/local/freesce contains, the from-scratch
procedure (build.sh -> install.sh -> make libs -> make test), and the
repo strategy: forks/own repos at github.com/aap/{ee-gcc,iop-gcc,freesce}
with the host fixes committed, so no fetch-and-apply.

## Known gaps / caveats (honest list)

- iopfixup: REBUILT after Claude's review (2026-08-15 afternoon) — see
  "Review fix round" below. The old list (relocs inside the LOAD
  segment, NOBITS file bytes, wrong sh_addr/sh_link, gp=0, dead code)
  is all fixed and re-validated.
- The free IOP chain has NO free ilbs or IOP headers yet: the cdstream
  validation uses SCE's iop.ilb/cdvdman.ilb and SCE's iop/include
  headers as local reference inputs (never installed/distributed).
  A free iop.ilb + clean-room IOP headers = the freesce IOP kernel
  work, deferred.
- iopcdtorsgen = C-only placeholder (no-op pass-through).
- bin2elf (BIN2OBJ) = minimal wrapper, not exercised against SCE
  usage patterns yet.
- The current /usr/local/freesce still has symlinks into dev trees
  (ee/gcc/* -> /u/aap/src/ee-gcc29, ee/include + ee/sample ->
  /u/aap/src/freesce/...) — the install.sh plan replaces these with
  real copies. Not yet executed.

## Review fix round (Claude's review, all re-validated with tool output)

iopfixup rewritten (structural bugs were real; my earlier validation
only compared .iopmod fields):
- alloc sections contiguous from load_off, NOBITS get no file bytes,
  filesz = end of last file-backed alloc section, memsz = filesz+bss
- sh_addr = layout addresses (SCE-style); .reginfo + input .shstrtab
  dropped; .rel.* interleaved after their target sections; .iopmod =
  SHT_LOPROC+128; sh_link rewritten for the re-indexed table
- modinfo = the Module symbol's layout addr, gp = data_addr + 0x8000
  (SCE's 0x1c20+0x8000 = 0x9c20 confirmed), bss = sbss-start..bss-end
  span aligned 8 (now matches SCE's 0x250 arithmetic)
  — SUPERSEDED, see "Review round 3": the gp and bss formulas were
  fitted to cdstream.irx alone and are wrong in general
- output now reads clean under readelf AND old objdump
- acceptance: `iop-gcc -g -e start -o x.irx cdstream.o cdstreament.s
  -ilb=cdvdman.ilb` with NO -nostdlib works (crt0's start is weak via
  `__asm__(".weak start")` — the C attribute is ignored by gcc 2.8.1)
- iop-path-setup now mirrors SCE's output verbatim (plain tool names,
  AR..BIN2OBJ set, IFIXUP/ILBDUMP naming, no LINK.o override)
- ioplibdump + bin2elf added (the two missing BIN2OBJ/ILBDUMP tools)
- build-sdk.sh build_libs now `make clean`s first (the ABI-mixed
  archive trap Claude found)

Review round 2 (2026-08-15 evening, after the libcdvd/libvu0 agent moved
to IOPRP300.IMG — all fixed and re-validated):
- rdychk.c serve-pointer spins: both are now the same 0x100000 loop as
  the error path (for (r = 0x100000; r != -1; r--)).  Verified in the
  TOOLCHAIN=sce object: the seed rides in the branch delay slot exactly
  like the reference (blez v1,a8 / lui v0,0x10), 6 lui 0x10 sites in
  both ours and SCE's rdychk.o.
- rdychk.c noinline: version-guarded (NOINLINE macro) — gcc 2.9
  ignores the attribute with a warning and never inlines these
  anyway; the attribute stays active for gcc 15.
- libvu0.a added to `all`; both libvu0 build paths (ps2dev sed+modern
  as, SCE 2.9 gas) now wrap the #APP blocks in .set noat/.set at —
  byte-identical output, zero warnings (the "r" operands attract $at
  in both compilers).
- ExitThread.c's SKY halt had the same `break 0xffff0` spelling
  binutils-15 rejects as Exit.c — fixed to `break 0x3ff,0x3f0`.
- Makefile SCEINC hoisted above the TOOLCHAIN branches: libpad/libcdvd
  now build under BOTH toolchains when a local SCE SDK is present
  (they were silently skipped by the default build).
- Docs: README status/next updated (13 bugs fixed+verified, IOP
  toolchain out of "Next"), REVERSING.md Part 2 boxes all ticked with
  the rdychk SCE_CD_debug bullet corrected to what the symbol table
  actually shows, plan file's stale ee-gdb lines resolved.
- Final state: clean make and make TOOLCHAIN=sce both build all 8
  archives with ZERO warnings; no .sdata/.sbss; e_flags 0x20924001;
  build-sdk.sh's make-clean guards the archive ABI.

## From-scratch procedure (2026-08-15 evening, validated)

build.sh + install.sh + Makefile libs/test implemented per the plan;
build-sdk.sh removed (superseded).  Full validation against the LOCAL
source repos (SRC=/tmp/freesce-fs/src, prefix /tmp/freesce-fs/dist):
- build.sh clean run rc=0: EE toolchain, newlib, dvp-as, SKY sim,
  ee-gdb (4.17-sky-990430), libgloss, IOP binutils 2.9.1 + gcc 2.8.1,
  specs (make-specs), IOP tools, crt0.o, libs, samples, tarball.
- install.sh dist -> inst: sky = hardlink of ee-run; VERSION carries
  all three source commits.
- make libs / make test against the installed prefix: t1-t4 ALL
  PASSED, t5 crt OK, hello fib(10)=55 + exit chain.
- sky.ld + libgloss crt0 + libidt + newlib program links and runs
  (libidt.a now survives the install_sdk refresh -- fixed path).
- IOP cdstream end-to-end with the installed toolchain: the .irx is
  STRUCTURALLY IDENTICAL to SCE's reference (section order index for
  index, incl. .shstrtab's position between .mdebug and .symtab --
  iopfixup re-ordered to match; rel sh_link -> symtab; NOBITS
  file-clean; gp 0x9c20; data 0x1d0 / bss 0x250 exact).
Bugs found and fixed during the run: iop gcc fresh-clone parser-file
mtime trap (touch c-gperf.h etc. before make -- gperf/bison stay
non-deps), gcc 2.8.1 make install rc=2 tolerance + xgcc copy,
install.sh dist positional arg, install_sdk libidt.a re-copy.

## Review round 3 (2026-08-15 night): the IOP invariants were overfitted

`irxcheck.py` and `iopfixup` had been calibrated against exactly one
SCE-built module (`/u/aap/src/regta/iop/cdstream.irx`).  Running the
checker over the 58 modules SCE ships in `/usr/local/sce/iop/modules`
gave **PASS=0 FAIL=58**.  Three separate `.iopmod` formulas turned out
to be coincidences of that one file — rule 9a's single-reference trap,
now written up in REVERSING.md 9a:

| field | was | is (measured over 59 modules) |
|---|---|---|
| `gp` | `.data addr + 0x8000` | small-area start + `0x7ff0` (`.sdata`, else `.sbss`, else `.bss`) — 59/59 |
| `bss_size` | small-area span rounded up to 8 | the RAW span, unrounded — 59/59 (48 spans are already 8-aligned, so cdstream could not show the difference) |
| `modinfo ptr` | `== .data addr` | wherever the `Module` symbol landed: only 31/59 sit at the start of `.data`, and 7 live in `.sdata`.  Checker now asserts only "inside a writable data section" |

Same coincidence in all three cases: cdstream's `.data` is 0x10 bytes
with the small area immediately after it, and its bss span (0x250) is
already 8-aligned.  `tinymod.c`, the only other module in the tree, was
built to look like cdstream and reproduced every one of them.

Also fixed while sweeping the corpus: zero-size alloc sections may share
an address with the next section (`libnet.irx` has an empty `.data` on
top of `.sdata`), `.mdebug`/`.sbss` are not always present (`.mdebug`
absent in all 58, `.sbss` in 47), and the `.text`-size assertion was
written as `assert A if cond else True`, which asserts nothing when the
condition is false.

Re-validated after the fix (commands, per rule 9b):

- `for f in /usr/local/sce/iop/modules/*.irx <cdstream.irx> lib/irxtest/tinymod.irx <our cdstream.irx + cdstream-s.irx>; do python3 tools/iop/irxcheck.py $f; done`
  → **PASS=62 FAIL=0**
- `python3 tools/iop/irxcheck.py --selftest /u/aap/src/regta/iop/cdstream.irx`
  → all 9 mutations rejected, "selftest OK"
- `make check-irx` → reference + freshly built `tinymod.irx` both clean
- cdstream.irx rebuilt with the corrected `iopfixup`
  (`iop-gcc -nostdlib -e start -G0 cdstream.o cdstreament.o -ilb=cdvdman.ilb`):
  `.iopmod` unchanged (ptr 0x1a50 entry 0x157c gp 0x9a50 text 0x1890
  data 0x1d0 bss 0x250), and `cmp` against the pre-fix build differs in
  exactly 6 bytes — the gcc temp-file name gcc embeds in `.mdebug`
  (`/tmp/ccRwBlQz.ilb.stub.s` vs `/tmp/ccTRYjgX.ilb.stub.s`).  So the
  old formulas really were indistinguishable on this file, and the fix
  changes nothing for it.

## Suggested review checks

1. iop-gcc gcc-2.8.1 commits (above): diffs are small — obstack.h
   (12+/6-), mode-only changes, .gitignore.
2. freesce/tools/iop/*.py: ELF/ilb parsing, the iopfixup writer
   (section table, phdr placement, .iopmod packing), make-specs.py
   (the 2.8.1 specs-file grammar rules are documented in the
   legacy-gnu-toolchain-porting skill — empty records need 3 newlines,
   non-empty 2, do_spec has no escapes).
3. Reproduce the validation: /tmp/iopcmp has the test artifacts;
   rebuild cdstream.irx via the driver (recipe in the ps2-reversing
   skill's IOP section).
4. build-sdk.sh diffs (build_sim ee-run naming, install_sdk .ld
   copies, new build_libgloss).
