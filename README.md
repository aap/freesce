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

Library-only development (needs an EE toolchain on PATH — either the
packaged one at $PREFIX/ee/gcc/bin or a local install):

    make TOOLCHAIN=sce

libpad/libcdvd are skipped automatically when no local SCE SDK
supplies the SIF RPC headers (sifcmd.h/sif.h); they come from a local
SCE SDK install until freesce ships its own SIF headers.  The default
`make` builds with the free ps2dev toolchain (gcc 15) — useful as a
strict-compiler check, but TOOLCHAIN=sce (the 2.9 drop-in) is the
parity build.

## Installed SDK layout (mirrors /usr/local/sce)

    ee/gcc/{bin,lib}   the EE toolchain (ee-gcc, ee-g++, ee-as, ee-ld,
                       ee-dvp-as, ...) + newlib
    ee/include         the freesce headers
    ee/lib             libraries, crt objects, app.cmd, linker scripts
    ee/bin             ctorgen
    ee/sample          example programs
    bin/ee-run         the SKY simulator (sky [options] elf [args];
                       bin/sky is a hardlink kept for the old name)
    bin/ee-gdb         gdb 4.17-sky-990430 with the simulator built in
    iop/gcc/           the IOP toolchain (mipsel-scei-elfl: gcc 2.8.1,
                       binutils 2.9.1, freesce specs, crt0.o)
    iop/bin/           the IOP module tools (ioplibgen, ioplibld,
                       iopfixup, iopcdtorsgen, iop-path-setup,
                       ioplibdump, bin2elf)

## Using it

    export PATH=/path/to/prefix/ee/gcc/bin:/path/to/prefix/bin:$PATH
    ee-gcc -nostartfiles -o app.elf \
      $F/crt0.o $F/crti.o $F/crtbegin.o app.o \
      -Wl,-T,$F/app.cmd -L$F -lgraph -ldma -lkernl \
      $F/crtend.o $F/crtn.o -lgcc
    sky app.elf

    For C++: build each object with ee-g++, run ctorgen over the
    objects (gcc 2.9 emits _GLOBAL_$I/_GLOBAL_$D functions but no
    .ctors entries) and link the resulting ctorreg.o after crtbegin.
    The full recipe is in ee/sample/sky/hello/Makefile and in
    ee-gcc-sky430/tests/t5_crt/t5.sh.  For the simulator use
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

REVERSING.md is the method: how to read the reference objects, the
delay-slot rules that account for most of the mistakes made so far, the
checklist for calling a library done — and the list of fixes still
outstanding in libpad and libcdvd.  Read it before touching either of
those or starting a new library.

MISSING.md covers the headers: what is verified against the SDK
originals and the three deliberate differences.

## Status

Done: toolchain, crt (binary-matched to the SDK), libgraph, libdma,
libpc, libvu0, libkernl (both flavours, functionally — enough to link
newlib and the samples), SKY simulator integration, regression suite,
CI packaging. A separate, ongoing effort is reconstructing libkernl for
byte-exact parity against each SDK vintage starting from 1.0; see
LIBKERNL-PLAN.md and issues.txt for that tracker's current state.

libpad and libcdvd (with SIF headers) are complete and verified: a
2026-08-15 review against the reference objects found 13 behavioural
bugs (four fatal); all were fixed and the reviewer re-ran every check
against the references.  See REVERSING.md part 2.

IOP side: the free mipsel-scei-elfl toolchain (iop-gcc: gcc 2.8.1 +
binutils 2.9.1) and the freesce reimplementations of SCE's module
tools (iop/tools/), validated end-to-end against SCE's cdstream.irx.

Next: newlib libc/libm (replaces the per-program monitor stubs and the
SCE libc header dependency), freesce SIF headers (unblocks libpad/
libcdvd on clean hosts), real-PS2 testing.

## CI

.github/workflows/build.yml builds the whole SDK on ubuntu-latest,
runs the regression suite, and uploads freesce-ee.tar.gz as an
artifact.  The prefix is cached keyed on the pinned ee-gcc branch
commits, so incremental runs skip the toolchain/sim rebuilds.
