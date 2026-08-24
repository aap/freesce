# freesce

A free, drop-in reimplementation of the Sony PS2 EE SDK, built around
the free 2.9-era EE toolchain (GirianSeed/ee-gcc) and the SKY
simulator.  Goal: link-level compatibility with the original SDK —
the crt is binary-matched against it (byte-identical .text for crt0,
crti and crtn), and the libraries build with the same ABI flags
(-mno-abicalls, e_flags 0x20924001).

## Layout

    ee/include/    reimplemented public headers (eestruct.h, eetypes.h, ...)
    ee/src/lib/    sources, one directory per library:
                     dma/  graph/  pad/  cdvd/  pc/  vu0/  kernl/
    ee/lib/        crt0.s/crti/crtn/crtbegin/crtend + app.cmd (sources);
                   built .a/.o also land here (not tracked)
    iop/           IOP crt0 (weak start) + tools/
    iop/tools/     reimplementations of SCE's IOP module tools
                   (ioplibgen/ioplibld/iopfixup/ioplibdump/bin2elf)
    tools/         ctorgen.sh (collects gcc 2.9 _GLOBAL_$I/_GLOBAL_$D ctors)
                   and genregs.py (regenerates ee/include/eeregs.h)
    regs/          register description fed to genregs.py
    ee/sample/     example programs (sky/hello: full boot chain on the sim)
    build.sh       build the whole SDK from source (see below)

## Building

From a fresh clone, the whole SDK is built from source and installed
in four steps:

    ./build.sh          # stage EVERYTHING into ./dist (see below)
    ./install.sh        # copy ./dist -> /usr/local/freesce (real files)
    make libs           # build the freesce libs against the installed
                        # toolchain and install them into the prefix
    make test           # regression suite + audits against the prefix

build.sh stages the EE toolchain (ee-gcc/g++ 2.9, newlib, ee-dvp-as),
the SKY simulator (ee-run) and ee-gdb, libgloss (libidt.a + the
linker scripts), the IOP toolchain (mipsel-scei-elfl gcc 2.8.1 +
binutils 2.9.1) with the freesce IOP module tools and specs, the
freesce libraries/crt, and the sample programs — then runs the
regression suite (t1-t5 + hello) against the staged prefix and
packages freesce-ee.tar.gz.  It writes only into ./dist (override
with --prefix); install.sh copies that to the real location, so the
system prefix is never touched by a build.  Sources default to
github.com/aap/{ee-gcc,iop-gcc} with branches pinned by env vars
(EE_GCC_REPO/IOP_GCC_REPO/..._COMMIT -- local paths work for offline
builds).  See the header comment in build.sh for all knobs.

Library-only development (needs the installed freesce SDK at $FSDK,
default /usr/local/freesce — override FSDK= for a staged prefix):

    make                  # freesce's own ee-gcc (the default, parity)
    make TOOLCHAIN=sce    # SCE's ee-gcc, comparing against the real SDK
    make TOOLCHAIN=ps2dev # the free ps2dev gcc 15 -- strict-compiler check

libpad/libcdvd build against freesce's own SIF headers (sifcmd.h/
sif.h); no local SCE SDK is needed for them (the SIF RPC runtime is
still a freesce TODO, but the headers suffice to build the libraries).
The default `make` is the self-contained parity build against the
prefix's own ee-gcc; TOOLCHAIN=ps2dev is an explicit strict-compiler
check, not the parity build.

## Installed SDK layout (mirrors /usr/local/sce)

    ee/gcc/{bin,lib}   the EE toolchain (ee-gcc, ee-g++, ee-as, ee-ld,
                       ee-dvp-as, ...) + newlib
    ee/include         the freesce headers
    ee/lib             libraries, crt objects, app.cmd, linker scripts
    ee/gcc/bin        the EE toolchain (ee-gcc, ee-g++, ee-as, ee-ld,
                      ee-dvp-as, ...) + newlib + ee-run (the SKY
                      simulator) + ee-gdb -- SCE's own layout
                      (EB-S8220's SCE/EE/GCC/bin); no bin/ at top level
    ee/bin            ctorgen
    ee/sample         example programs
    iop/gcc/           the IOP toolchain (mipsel-scei-elfl: gcc 2.8.1,
                       binutils 2.9.1, freesce specs, crt0.o)
    iop/bin/           the IOP module tools (ioplibgen, ioplibld,
                       iopfixup, iopcdtorsgen, iop-path-setup,
                       ioplibdump, bin2elf)

## Using it

    export PATH=/path/to/prefix/ee/gcc/bin:$PATH
    ee-gcc -nostartfiles -o app.elf \
      $F/crt0.o $F/crti.o $F/crtbegin.o app.o \
      -Wl,-T,$F/app.cmd -L$F -lgraph -ldma -lkernl \
      $F/crtend.o $F/crtn.o -lgcc
    ee-run app.elf

    For C++: build each object with ee-g++, run ctorgen over the
    objects (gcc 2.9 emits _GLOBAL_$I/_GLOBAL_$D functions but no
    .ctors entries) and link the resulting ctorreg.o after crtbegin.
    The full recipe is in ee/sample/sky/hello/Makefile and in
    ~/src/ps2rev/eegcc/2.9-sky-990430/src/tests/t5_crt/t5.sh.  For the simulator use
    crt0_sky.o and -lkernl_sky instead of crt0.o/-lkernl.

## Debugging with ee-gdb

ee-gdb is gdb 4.17-sky-990430 with the SKY simulator compiled in, so
you can debug a simulator run like you would a hardware session:

    ee-gdb -q hello.elf
    (gdb) target sim        # connect to the built-in simulator
    (gdb) load              # MANDATORY: sim targets load only here;
                            # `run` first prints "No program loaded"
    (gdb) break main
    (gdb) run               # "CPU context is now master" from the SKY engine

    (gdb) info registers pc # e.g. pc = 0x10150 (main)
    (gdb) x/2i $pc          # disassemble around the pc
    (gdb) next              # step / next / continue all work
    (gdb) quit

It is a 1999 gdb: no pretty-printers or python, and its heuristic
prologue parser warns on some stripped ELFs (cosmetic).

## Reconstructing a library

Trackers, findings logs, and RE methodology notes (REVERSING.md,
LIBKERNL-PLAN.md, issues.txt, MISSING.md, ...) aren't specific to this
branch's SDK vintage, so they live on the `docs` branch instead of
here. Check it out alongside this branch with:

    git worktree add ../freesce-docs docs

REVERSING.md there is the method: how to read the reference objects,
the delay-slot rules that account for most of the mistakes made so
far, the checklist for calling a library done. MISSING.md covers the
headers: what is verified against the SDK originals and the three
deliberate differences.

## Status

Done: toolchain, crt (binary-matched to the SDK), libgraph, libdma,
libpc, libvu0, libkernl (both flavours, functionally — enough to link
newlib and the samples), SKY simulator integration, regression suite,
CI packaging. A separate, ongoing effort is reconstructing every
library for byte-exact parity against each SDK vintage, tracked as
one branch per vintage (`sdk-1.0`, `sdk-2.0`, `sdk-2.4`, `sdk-3.0.3` —
this branch); see LIBKERNL-PLAN.md and issues.txt on the `docs` branch
for that tracker's current state.

libpad and libcdvd (with SIF headers) are complete and verified: a
2026-08-15 review against the reference objects found 13 behavioural
bugs (four fatal); all were fixed and the reviewer re-ran every check
against the references.  See REVERSING.md part 2.

IOP side: the free mipsel-scei-elfl toolchain (iop-gcc: gcc 2.8.1 +
binutils 2.9.1) and the freesce reimplementations of SCE's module
tools (iop/tools/), validated end-to-end against SCE's cdstream.irx.

Next: newlib libc/libm (replaces the per-program monitor stubs and the
SCE libc header dependency), freesce SIF RPC runtime (sifrpc.o/sifcmd.o
-- the headers exist and suffice for libpad/libcdvd), real-PS2 testing.

## CI

.github/workflows/build.yml builds the whole SDK on ubuntu-latest,
runs the regression suite, and uploads freesce-ee.tar.gz as an
artifact.  The prefix is cached keyed on the pinned ee-gcc branch
commits, so incremental runs skip the toolchain/sim rebuilds.
