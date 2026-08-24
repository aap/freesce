# freesce from scratch: what goes into /usr/local/freesce and how to build it

> Status: design proposal for aap, 2026-08-15. Nothing here is executed yet.

**Goal:** a single procedure — clone the repos, run build.sh, run install.sh —
that produces a complete, self-contained /usr/local/freesce with NO symlinks
into dev trees, then a separate target to build and test the freesce libs.

**Current state (updated 2026-08-16):** /usr/local/freesce is now
SELF-CONTAINED — every file is a real copy.  The old patchwork is gone:
ee/gcc/{bin,ee,lib} (were symlinks into /u/aap/src/ee-gcc29) and
ee/{include,sample} (were symlinks into the repo) are real dirs, and
the 34 newlib header symlinks under
ee/gcc/lib/gcc-lib/ee/2.9-ee-991111-01/include/ that pointed at
/usr/local/sce now point at the prefix itself (RELATIVE targets, so
the tree stays relocatable).  The one deliberate link is
ee/gcc/src -> the local ee-gcc checkout (the compiler repo, separate;
see inventory A).  IOP was always real files; the only links are the
14 in-prefix iop-* convenience names in iop/gcc/bin.
Original state as first surveyed (kept for reference):
- ee/gcc/{bin,lib,ee} -> /u/aap/src/ee-gcc29 (built toolchain tree in home)
- ee/include -> /u/aap/src/freesce/include, ee/sample -> /u/aap/src/freesce/sample
- bin/sky -> ee-run (the only intentional alias)
- iop/* was installed by hand (real files, but not scripted)

---

## 1. THE INVENTORY — everything /usr/local/freesce must contain

### A. EE toolchain (repo: github.com/GirianSeed/ee-gcc, branch 2.9-ee-991111-01)

| artifact | build step | lands in |
|---|---|---|
| ee-gcc/ee-as/ee-ld/... (gcc 2.9 + binutils 2.9.1, target `ee`) | configure + make + install | ee/gcc/bin/, ee/gcc/lib/ |
| libgcc.a + specs (gcc-lib/ee/2.9-ee-991111-01/) | same install | ee/gcc/lib/gcc-lib/ee/ |
| newlib (Sony r5900 + sysmec ports): libc.a libm.a libg.a + headers + ldscripts | make all-target-newlib + install | ee/gcc/ee/{include,lib}/ |

SCE's own toolchain build structure (HowToInstall_e.txt in
/usr/local/sce/ee_gcc_030926_patch_01/, 2026-08-16): the source tree
lives at `$SCE/ee/gcc/src` (gcc/, gas/, ld/, gdb/ inside), patched in
place, then rebuilt out-of-tree: `cd $SCE/ee/gcc; mkdir build; cd
build; ../config.sh; make all; make install; cd gdb; make
install-gdbtk; make install-info`.  config.sh is the 3.2-era configure
wrapper; the 2.9 era used the unified Cygnus tree's own top-level
`configure` instead (what build.sh runs in $SRC/toolchain/build).
Recreating the structure: `/usr/local/freesce/ee/gcc/src` is a
SYMLINK to the local ee-gcc checkout (/u/aap/src/freesce/src/toolchain)
until the public repo exists — the compiler tree stays a SEPARATE
repo (github.com/aap/ee-gcc, build.sh's EE_GCC_REPO default); only the
installed binaries are part of the freesce prefix.

Host flags (already proven): CC="gcc -std=gnu89 -fcommon -Wno-*...",
configure --host/--build=i686-pc-linux-gnu --disable-nls --disable-gdbtk.

### B. SKY simulator + libgloss (same repo, branch 2.9-sky-990430)

| artifact | build step | lands in |
|---|---|---|
| ee-run (sim/mips/run, target mips64r5900-sky-elf) | make all-sim | bin/ee-run (+ sky alias) |
| sky.ld, r5900.ld | copy from libgloss/mips | ee/lib/ |
| libidt.a (IDT monitor lib, built with ee-gcc) | libgloss configure + make -C mips CC=ee-gcc | ee/lib/ |
| regression tests t1-t5 | run from the source checkout, not installed | — |

### C. freesce repo (needs creating on github; currently /u/aap/src/freesce, not a git repo)

| artifact | build step | lands in |
|---|---|---|
| include/*.h (SDK-compatible headers) | make headers (genregs for eeregs.h) | ee/include/ |
| lib/*.a (libdma libgraph libpad libpc libcdvd) | make TOOLCHAIN=sce | ee/lib/ |
| crt objects: crt0.o crt0_sky.o crti/crtn/crtbegin/crtend | prebuilt in repo | ee/lib/ |
| libkernl.a + libkernl_sky.a | in repo (other agent's work) | ee/lib/ |
| app.cmd (link script) | copy | ee/lib/ |
| tools/ctorgen.sh | copy | ee/bin/ctorgen |
| tools/iop/{ioplibgen,ioplibld,iopfixup,iopcdtorsgen,iop-path-setup,make-specs.py} | python, no build | iop/bin/ |
| iop/crt0.c | compiled by iop-gcc | iop/gcc/mipsel-scei-elfl/lib/crt0.o |
| sample/ | copy | ee/sample/ |

### D. IOP toolchain (repo: GirianSeed/iop-gcc, branch gcc-2.8.1)

Layout deviation from SCE, DELIBERATE (tidy beats faithful, aap
2026-08-16): SCE had no iop/bin — its IOP module tools lived in the
top-level /usr/local/sce/bin.  freesce keeps them in iop/bin/
(ioplibgen/ioplibld/iopfixup/iopcdtorsgen/iop-path-setup/ioplibdump/
bin2elf) and the compiler in iop/gcc/bin/.  If anything ever expects
the odd /usr/local/sce/bin-style path, add symlink shims then, not
the other way round.

| artifact | build step | lands in |
|---|---|---|
| iop-gcc/iop-as/... (gcc 2.8.1 + binutils 2.9.1, mipsel-scei-elfl) + iop-* symlinks | configure + make + install (xcopied driver; texi install dies — fine) | iop/gcc/{bin,lib,include,info,man}, iop/gcc/mipsel-scei-elfl/ |
| freesce specs (module pipeline) | tools/iop/make-specs.py, run at install time | iop/gcc/lib/gcc-lib/mipsel-scei-elfl/2.8.1/specs |
| crt0.o | iop-gcc -c freesce/iop/crt0.c | iop/gcc/mipsel-scei-elfl/lib/ |

Known 2.8.1 traps (all documented in legacy-gnu-toolchain-porting skill):
parser-file mtime ties, exec-bit sweep after checkout, obstack.h,
makeinfo failure -> manual xgcc install.

### E. Validation targets

- t1-t4 (SKY sim regression) + t5 (full crt chain, demoreel) — needs SCE
  libkernl/libscf/libsdr borrowed until the other agents finish them
- ee/sample/sky/hello build + run under ee-run
- freesce libs parity: readelf flags 0x20924001, symbol/byte audits
  (make TOOLCHAIN=sce)
- cdstream.irx end-to-end (regta) — needs SCE iop.ilb/cdvdman.ilb + SCE
  IOP headers as local reference inputs; NOT part of the free install

### F. NOT free yet (explicitly borrowed, never installed by the script)

- EE: libkernl.a (real syscalls), libscf.a, libsdr.a — other agents
- IOP: iop.ilb + cdvdman.ilb (kernel import libs) and the SCE IOP
  headers (kernel.h, sif.h, introld.h, libcdvd.h, stdio) — the
  freesce IOP kernel work. A free iop.ilb (21 kernel libs, one E-line
  per export) + clean-room headers = the prerequisite for a fully free
  IOP toolchain test; format fully understood (ps2sdk's irx.h/kernel
  exports are the model)
- EE gdb — BUILT 2026-08-15 (gdb 4.17-sky-990430, host fixes committed
  as ed8ee398 on 2.9-sky-990430); installed at
  /usr/local/freesce/ee/gcc/bin/ee-gdb.  Classic sim flow: target sim, load,
  run.

---

## Repo + versioning strategy (2026-08-16, aap + hermes)

Three repos: **ee-gcc**, **iop-gcc**, **freesce** (the SDK side).  NO
submodules, ever -- .gitmodules would bake compiler URLs into the
freesce repo, and the org/host decision is deliberately deferred.

- **ee-gcc**: one branch per SCE version line.  Now: `2.9-ee-991111-01`
  (the reconstructed Cygnus 2.9 tree) and `2.9-sky-990430` (sim + gdb).
  Future: `3.2-ee-030926`/`040921` when the DWARF reconstruction lands,
  `2.9-ee-990721` if the EB-S8220 source tree gets one.  OUR host/build
  fixes commit ON their version branch -- they are that version's build
  support, not a separate version.  Tags optional for release points;
  CI pins commit SHAs via the *_COMMIT env vars.
- **iop-gcc**: one line, branch `gcc-2.8.1` (= iop-990806).  The three
  host-fix commits (574808f obstack, 30891a1 exec bits, b8b3b54
  .gitignore) are PUSHED to the aap/iop-gcc fork (2026-08-16).
- **Local checkouts (2026-08-16)**: the forks live at ~/src/{ee-gcc,
  iop-gcc} (origin = git@github.com:aap/*).  Branch worktrees:
  ~/src/ee-gcc991111 (2.9-ee-991111-01), ~/src/ee-gcc-sky430
  (2.9-sky-990430), ~/src/iop-gcc281 (gcc-2.8.1).  freesce's
  src/{toolchain,sky,iop} and the prefix's ee/gcc/src + iop/gcc/src
  are symlinks to them.
- **freesce**: main, SDK side only.  build.sh consumes
  repo+branch+commit: defaults derive from ONE `REPO_BASE`
  (https://github.com/aap for now -- the ps2-org / self-host decision
  is a single-line change) with per-repo env overrides accepting local
  paths; checkouts under SRC/ (toolchain, sky, iop) are used as-is and
  never fetched.
- **Remotes/URLs**: nothing is baked into history.  When we push,
  `git remote set-url` + push -- or add our repo as origin and keep the
  current upstreams (GirianSeed iop-gcc origin, the ee-gcc bundle) as
  `upstream`.  aap's call; nothing to prepare now.
- **Binary reference versions** (sce_24's 2.9/2.95/2.96/3.2 binaries,
  the 3.2-ee-040921 install) stay OUTSIDE the repos -- reference
  artifacts, reverse targets, never build sources.

## 2. PROPOSED PROCEDURE

STATUS (2026-08-15 night): IMPLEMENTED AND VALIDATED -- build.sh +
install.sh are in the tree (build.sh = the old build-sdk.sh extended
with ee-gdb, the IOP toolchain, IOP extras, aap/* repo defaults and
local-path overrides; install.sh = rsync + sky hardlink; build-sdk.sh
deleted), the Makefile gained the post-install `libs`/`test` targets,
README + CI updated.  A full from-scratch run against the LOCAL source
repos passed end-to-end: t1-t5 + hello green, sky.ld+libidt links and
runs, and the IOP cdstream.irx recipe reproduces SCE's file structure
section-for-section (details + the parser-mtime/libidt/rc=2 pitfalls
fixed along the way are in REVIEW-NOTES.md and the freesce skill).
Open questions 2 and 5 are resolved below.

```
git clone https://github.com/aap/freesce
cd freesce
./build.sh            # fetch compiler repos + build EVERYTHING into ./dist (staging)
./install.sh          # copy ./dist -> /usr/local/freesce (real files, no symlinks)
make libs             # build freesce libs against the installed toolchain
make test             # t1-t5, sample, audits
```

Pre-step (current state): NOTHING is pushed yet. Local commits are
staged for Claude's review (see /u/aap/src/freesce/REVIEW-NOTES.md):
- iop-gcc gcc-2.8.1: 3 commits (obstack.h fix, exec-bit restore,
  .gitignore)
- ee-gcc local repos: 20c7e26b / 302f0156 still unpushed; build
  scripts + t5 link script + .gitignores uncommitted (aap to curate)
The repos will live at github.com/aap/{ee-gcc,iop-gcc,freesce}
(GirianSeed is NOT aap's account — the current default in build-sdk.sh
must change before use).

### build.sh (= today's build-sdk.sh minus install)

- fetch_sources: clone ee-gcc (twice: toolchain + sky branches) and
  iop-gcc into src/, pin commits via env (CI) — EXACTLY what
  build-sdk.sh already does; just add iop-gcc
- builds: EE toolchain (+newlib), sim, libgloss, IOP toolchain — all
  installed into $here/dist with the same layout as /usr/local/freesce
- IOP extras at stage time: run make-specs.py against the staged
  gcc-lib, build crt0.o with the staged iop-gcc, copy iop tools
- idempotent stages (already the case): CI caches dist/
- optional: tar dist -> freesce-<ver>.tar.gz release artifact

### install.sh [prefix] (default /usr/local/freesce)

- plain recursive copy (rsync -a or cp -a) from dist/ — every file real;
  NO aliases (the sky hardlink idea was dropped 2026-08-16: "sky" was
  never an original name)
- writes VERSION (repo commits + date)
- no sudo needed if prefix owned by the user (current setup ✓)

### make libs / make test (post-install targets)

- build libs against the INSTALLED toolchain (PATH=/usr/local/freesce/ee/gcc/bin,
  make TOOLCHAIN=sce), install into the prefix's ee/{include,lib}
- test: t1-t4, t5 (with borrowed SCE libs if present, else skipped),
  sample hello, header-parity + symbol audits, optional cdstream with
  SCE reference inputs

---

## 3. OPEN QUESTIONS FOR AAP

1. **Repo layout**: freesce repo + fetch scripts (my proposal) vs git
   submodules? The compiler trees are big; fetch+pinned-commit is the
   norm for toolchain builds. Also: freesce needs `git init` + first
   push; ee-gcc has UNPUSHED commits (20c7e26b / 302f0156); iop-gcc
   origin = ? (local repo, origin exists — confirm it's the github one).
2. **build.sh/install.sh split** as above, or keep one script with
   --stage/--install/--test flags?  (Resolved: split, as implemented.)
3. **IOP v1 without free ilbs/headers** — toolchain installs and works,
   but the free-tree IOP tests need the SCE iop.ilb/headers present on
   the machine (as now). Acceptable for the first release?
4. **Alias policy**: sky -> ee-run hardlink, or only ee-run?
   (Resolved 2026-08-16: NO alias — "sky" was never an original name.)
5. **ee-run location**: bin/ee-run (current) vs ee/gcc/bin/ee-run
   (SCE put ee-gdb in ee/gcc/bin/)?
   (Resolved 2026-08-16: BOTH live in ee/gcc/bin, per EB-S8220's
   SCE/EE/GCC/bin layout; the top-level bin/ is gone.)
6. **The two EE libs still borrowed** (libkernl/libscf/libsdr): the
   procedure leaves hooks (tests skip when absent) — OK?

---

## 4. FILES TOUCHED

- /u/aap/src/freesce/build.sh — new (from build-sdk.sh's fetch+build+sim+libgloss+package)
- /u/aap/src/freesce/install.sh — new (dist -> prefix copy, no symlinks)
- /u/aap/src/freesce/build-sdk.sh — retired or kept as thin wrapper
- /u/aap/src/freesce/Makefile — add libs/test/install targets or keep as plain scripts
- /u/aap/src/freesce/tools/iop/make-specs.py — takes the staged gcc-lib path (already does)
- README — the from-scratch procedure, front and center
