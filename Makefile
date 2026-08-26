# freesce -- clean reimplementation of the SCE PS2 EE libraries.
#
# Builds with one of three toolchains:
#
#	make				freesce's own ee-gcc, built from source by
#					./build.sh && ./install.sh (default)
#	make TOOLCHAIN=sce		SCE's ee-gcc, for comparing against the
#					real SDK install in /usr/local/sce
#	make TOOLCHAIN=ps2dev		the free ps2dev toolchain (gcc 15) --
#					an explicit strict-compiler check,
#					NOT the parity build
#
# The freesce and sce builds use the same 2.9-era compiler and flags, so
# both are parity builds; freesce is the self-contained one (no SDK
# needed).  All builds use freesce's own ee*.h out of ee/include/, which
# -I puts ahead of any SDK or ps2sdk headers on the system.
#
# Layout (mirrors the SCE SDK's own tree):
#
#	ee/include/	the reimplemented public headers
#	ee/src/lib/	sources, one directory per library (dma graph pc
#			pad cdvd vu0 kernl dev)
#	ee/lib/		the built .a files, their objects, and the crt
#			sources + app.cmd that install into the prefix
#	iop/		IOP crt0.c + tools/ (the module-tool reimplementations)
#	regs/ tools/	regenerator for ee/include/eeregs.h

TOOLCHAIN ?= freesce

# Where ./build.sh staged and ./install.sh installed the freesce SDK.
# The default toolchain lives inside it.
FSDK ?= /usr/local/freesce

# libvu0.c is C with inline VU0-macro assembly, written in the 2.9-era
# gas dialect (bare vfN/ACC/Q, numeric base registers).  The ps2dev
# build compiles to assembly and sed-rewrites the register tokens for
# the modern assembler; the freesce/sce builds feed the 2.9 gas
# directly (see the libvu0.a rule below).
PS2DEV   ?= /usr/local/ps2dev
PS2SDK   ?= $(PS2DEV)/ps2sdk
CROSS    := $(PS2DEV)/ee/bin/mips64r5900el-ps2-elf-

# libpad/libcdvd build against freesce's own SIF headers (sifcmd.h/
# sif.h in ee/include).  A local SCE SDK, when present, only adds an
# extra header path for the sce build; override SCEINC= to force the
# two libraries off.
SCEINC     := $(wildcard /usr/local/sce/ee/include)
SCELIBCINC := $(wildcard /usr/local/sce/ee/gcc/ee/include)

ifeq ($(TOOLCHAIN),ps2dev)
CC       := $(CROSS)gcc
AR       := $(CROSS)ar
# -G0 keeps everything out of the small data sections, the ps2dev convention.
#
# -fno-strict-aliasing is not optional.  The libraries build GS packets by
# writing a whole 64-bit register value through a pointer to the bitfield
# struct that overlays it (GSREG() in libgraph_i.h, and the same trick at
# every packet site).  That is type punning, and gcc 15 at -O2 is entitled to
# reorder those stores against reads of the struct; SCE's gcc 2.x was not
# doing that analysis, which is why the original code gets away with it.
#
# ps2sdk's headers come after ee/include/, so freesce's own win; only the
# libraries that call into ps2sdk (libpad's SIF RPC) need them.
CFLAGS   := -O2 -G0 -fno-strict-aliasing -I ee/include \
            -I $(PS2SDK)/ee/include -I $(PS2SDK)/common/include
else ifeq ($(TOOLCHAIN),sce)
CC       := ee-gcc
AR       := ar
# The SDK headers are only needed by libpad/libcdvd's SIF RPC includes
# (sifcmd.h/sif.h); ee/include/ still comes first, so freesce's own
# headers win where both exist.  Those two libraries also use libc
# headers (string.h etc.) which live in the SCE gcc include dir.
# Without a local SCE SDK both are dropped and the two libraries are
# skipped (see SIFLIBS below).
# -mno-abicalls matches the e_flags of SCE's own SDK objects (0x20924001:
# noreorder, mips3, no cpic); the 2.9 driver defaults to cpic, which
# ld refuses to mix with non-cpic program objects.  -G0 keeps every
# global out of .sdata/.sbss like the SDK objects (the 2.9 default -G8
# scatters <=8-byte globals there).
CFLAGS  := -O2 -mno-abicalls -G0 -I ee/include \
           $(if $(SCEINC),-I $(SCEINC)) $(if $(SCELIBCINC),-I $(SCELIBCINC))
else
# TOOLCHAIN=freesce (default): the prefix's own ee-gcc, built from source.
CC       := $(FSDK)/ee/gcc/bin/ee-gcc
AR       := $(FSDK)/ee/gcc/bin/ee-ar
# libc headers (string.h etc.) come from the prefix's newlib; the same
# flag/ABI comment as the sce branch applies (-mno-abicalls, -G0).
# A local SCE SDK, when present, adds its header path as a fallback;
# ee/include/ comes first either way, so freesce's headers always win.
CFLAGS  := -O2 -mno-abicalls -G0 -I ee/include \
           -I $(FSDK)/ee/gcc/ee/include \
           $(if $(SCEINC),-I $(SCEINC))
endif

ASFLAGS  := $(CFLAGS) -x assembler-with-cpp

LIBDIR   := ee/lib

# libpad and libcdvd talk to the IOP over SIF RPC and need SIF headers
# (sifcmd.h/sif.h -- freesce's own, in ee/include) plus libc headers
# (string.h, from the prefix newlib or ps2sdk).  The libc-header check
# is a compiler probe, so the gate works under every toolchain; set
# SCEINC= to force the two libraries off.  (The SIF RPC runtime --
# sifrpc.o/sifcmd.o -- is still a freesce TODO; the headers suffice
# for building the libraries.)
SIFLIBS :=
HAVE_LIBC_HDRS := $(shell printf '#include <string.h>\n' | $(CC) $(CFLAGS) -E -x c - >/dev/null 2>&1 && echo yes)
ifneq ($(strip $(SCEINC) $(wildcard ee/include/sifcmd.h)),)
ifneq ($(strip $(HAVE_LIBC_HDRS)),)
SIFLIBS := $(LIBDIR)/libpad.a $(LIBDIR)/libcdvd.a
endif
endif

all: $(LIBDIR)/libdma.a $(LIBDIR)/libgraph.a $(SIFLIBS) \
     $(LIBDIR)/libpc.a $(LIBDIR)/libvu0.a $(LIBDIR)/libkernl.a \
     $(LIBDIR)/libkernl_sky.a $(LIBDIR)/libdev.a crt

# eeregs.h is generated from a register description rather than maintained by
# hand, so that a field's mask, shift, bitfield member and accessor cannot
# drift apart.  Not wired into `all`: the generated header is checked in, and
# regenerating needs python.
headers: ee/include/eeregs.h

ee/include/eeregs.h: regs/ee.regs regs/ee.preamble tools/genregs.py
	python3 tools/genregs.py regs/ee.regs regs/ee.preamble > $@

# SDK 2.4's libdma.a has no ERX module support yet (same gap as libpc/
# libgraph) -- defence.o already exists at 2.4 though, so it stays; no
# libdma_erxexport.o/libdma_entry.o (those arrive later, see sdk-3.0.3).
DMAOBJS   = $(LIBDIR)/libdma.o $(LIBDIR)/libdma_defence.o

GRAPHOBJS = $(LIBDIR)/graph001.o \
            $(LIBDIR)/graph002.o \
            $(LIBDIR)/graph003.o \
            $(LIBDIR)/graph004.o \
            $(LIBDIR)/graph005.o \
            $(LIBDIR)/graph006.o \
            $(LIBDIR)/graph007.o \
            $(LIBDIR)/graph008.o \
            $(LIBDIR)/graph009.o \
            $(LIBDIR)/graph010.o \
            $(LIBDIR)/graph011.o \
            $(LIBDIR)/graph012.o \
            $(LIBDIR)/graph013.o \
            $(LIBDIR)/graph014.o \
            $(LIBDIR)/graph015.o \
            $(LIBDIR)/graph016.o \
            $(LIBDIR)/graph017.o \
            $(LIBDIR)/graph018.o \
            $(LIBDIR)/graph019.o \
            $(LIBDIR)/graph020.o \
            $(LIBDIR)/graph021.o \
            $(LIBDIR)/graph022.o \
            $(LIBDIR)/graph023.o \
            $(LIBDIR)/graph024.o \
            $(LIBDIR)/graph025.o \
            $(LIBDIR)/graph026.o \
            $(LIBDIR)/graph027.o \
            $(LIBDIR)/graph028.o \
            $(LIBDIR)/graph029.o \
            $(LIBDIR)/graph030.o \
            $(LIBDIR)/graph031.o
# SDK 2.4's libgraph.a has no ERX module support yet, same as libpc -- no
# graph_erxexport.o/libgraph_entry.o (those arrive later, see sdk-3.0.3).

# SDK 2.4's libpad.a has no ERX module support yet, same gap as libpc/
# libgraph/libdma -- one flat libpad.o member, no libpad_entry.o/
# erxexport.o (those arrive later, see sdk-3.0.3).
PADOBJS   = $(LIBDIR)/libpad.o

# SDK 2.4's libpc.a has no ERX module support yet -- one flat libpc.o member,
# no defence.o/entry.o/erxexport.o (those arrive later, see sdk-3.0.3).
PCOBJS    = $(LIBDIR)/libpc.o

# libcdvd mirrors the original archive's one-function-per-object layout
# (cdvd000.o = the SIF/state machine, cdvd0NN.o = one or two API functions
# each, cdvd047/048 = the St*/CddaSt* stream families).  The original also
# carries cdvd007, cdvd016, cdvd019, cdvd024-034, cdvd038, cdvd040-045 and
# cdvd049-069 as EMPTY translation units (functions ifdef'd out of the SDK's
# master source); empty members are omitted as they contribute nothing.
CDVDOBJS = $(LIBDIR)/cdvd000.o \
           $(LIBDIR)/cdvd001.o \
           $(LIBDIR)/cdvd002.o \
           $(LIBDIR)/cdvd003.o \
           $(LIBDIR)/cdvd004.o \
           $(LIBDIR)/cdvd005.o \
           $(LIBDIR)/cdvd006.o \
           $(LIBDIR)/cdvd008.o \
           $(LIBDIR)/cdvd009.o \
           $(LIBDIR)/cdvd010.o \
           $(LIBDIR)/cdvd011.o \
           $(LIBDIR)/cdvd012.o \
           $(LIBDIR)/cdvd013.o \
           $(LIBDIR)/cdvd014.o \
           $(LIBDIR)/cdvd015.o \
           $(LIBDIR)/cdvd017.o \
           $(LIBDIR)/cdvd018.o \
           $(LIBDIR)/cdvd020.o \
           $(LIBDIR)/cdvd021.o \
           $(LIBDIR)/cdvd022.o \
           $(LIBDIR)/cdvd023.o \
           $(LIBDIR)/cdvd035.o \
           $(LIBDIR)/cdvd036.o \
           $(LIBDIR)/cdvd037.o \
           $(LIBDIR)/cdvd039.o \
           $(LIBDIR)/cdvd046.o \
           $(LIBDIR)/cdvd047.o \
           $(LIBDIR)/cdvd048.o \
           $(LIBDIR)/rdychk.o
# SDK 2.4's libcdvd.a has no ERX module support yet either -- no
# libcdvd_erxexport.o/libcdvd_entry.o (those arrive later, see sdk-3.0.3).
# The real member-count growth (51 at 2.4 vs 73 at 3.0.3) still needs its
# own scoping pass; this is just the ERX-module part of that gap.

$(LIBDIR)/libdma.a: $(DMAOBJS)
	rm -f $@
	$(AR) r $@ $(DMAOBJS)

$(LIBDIR)/libgraph.a: $(GRAPHOBJS)
	rm -f $@
	$(AR) r $@ $(GRAPHOBJS)

$(LIBDIR)/libpad.a: $(PADOBJS)
	rm -f $@
	$(AR) r $@ $(PADOBJS)

$(LIBDIR)/libpc.a: $(PCOBJS)
	rm -f $@
	$(AR) r $@ $(PCOBJS)

$(LIBDIR)/libcdvd.a: $(CDVDOBJS)
	rm -f $@
	$(AR) r $@ $(CDVDOBJS)

VU0OBJS   = $(LIBDIR)/libvu0.o $(LIBDIR)/libvu0_erxexport.o \
            $(LIBDIR)/libvu0_entry.o

# libdev -- the dev-mode control library.  Members so far: devvif0.o
# and devvu0.o (reconstructed from the frozen 2.4/3.0.3 reference),
# plus the entry/erxexport pair.  devvif0.o is byte-identical across
# 2.4/3.0.3; devvu0.o is NOT -- 2.4's sceDevVu0GetCnd is a different
# function (224B, no vf dump) while 3.0.3's is 364B with 32 sqc2; the
# sources reconstruct the 3.0.3/TOOL shape.  Still missing for full
# archive parity: devgif.o, devvif1.o, devvu1.o, devfont.o (the
# console/font implementation).  NOTE: until those exist, linking
# through sceDevGetErxEntries pulls undefined members -- normal links
# never touch the erx path.
DEVOBJS   = $(LIBDIR)/devvif0.o $(LIBDIR)/devvu0.o \
            $(LIBDIR)/libdev_entry.o $(LIBDIR)/libdev_erxexport.o

$(LIBDIR)/libdev.a: $(DEVOBJS)
	$(AR) r $@ $(DEVOBJS)

# devvu0's reference interleaves its cfc2/store pairs (no hoisting):
# the scheduling pass must be off, same as libvu0 (whose reference was
# built the same way).  devvif0 matches with scheduling on.  The
# COP2 asm is written in the 2.9-era dialect (bare vfN/viN): the
# ps2dev build sed-rewrites the register tokens before the modern
# assembler, exactly like libvu0 (the 2.9 gas accepts the $-spellings
# too, so the SCE branch compiles directly).
$(LIBDIR)/devvu0.o: devvu0.c | $(LIBDIR)
ifeq ($(TOOLCHAIN),ps2dev)
	$(CC) $(CFLAGS) -fno-schedule-insns -fno-schedule-insns2 -S $< -o $@.s
	sed -e 's/\bvf\([0-9][0-9]*\)/$$vf\1/g; s/\bvi\([0-9][0-9]*\)/$$vi\1/g' \
	    -e 's/#APP$$/#APP\n	.set noat/' \
	    -e 's/#NO_APP$$/	.set at\n#NO_APP/' \
	    $@.s | $(CROSS)as -64 -mabi=eabi -o $@ -
	rm -f $@.s
else
	$(CC) $(CFLAGS) -fno-schedule-insns -fno-schedule-insns2 -c $< -o $@
endif

$(LIBDIR)/libvu0.a: $(VU0OBJS)
	$(AR) r $@ $(VU0OBJS)

# libvu0.c is C with inline VU0-macro assembly, in the style of the
# SDK's own samples (ee/sample/basic3d/vu0/vu0.c).  The assembler
# dialect is the 2.9-era spelling (bare vfN registers, bare ACC/Q,
# numeric base registers in memory operands).  The modern assembler
# wants $vfN/$ACC/$Q, so the ps2dev build compiles to assembly and
# sed-rewrites the register tokens before assembling; the SCE build
# feeds the file to the 2.9 gas directly.  Both paths wrap the asm
# blocks in .set noat/.set at: the templates take "r" operands and both
# compilers happily allocate $at, which makes each gas warn 19-22 times
# otherwise (verified: the directives change nothing, output is
# byte-identical).  The asm blocks carry no return: the compiler
# epilogue plus the assembler's delay-slot pass reproduce the original
# object's function tails.
# -fno-schedule-insns is load-bearing for parity: the reference objects
# were built with the instruction scheduler off, and cc1 otherwise
# rotates independent load/store groups (e.g. sceVu0CopyMatrix's
# four-quad sequence).  Verified: with the flags, the movers are
# byte-identical; without, both SCE's b/r4 cc1 and ours rotate.
VU0_PARITYFLAGS = -fno-schedule-insns -fno-schedule-insns2
$(LIBDIR)/libvu0.o: ee/src/lib/vu0/libvu0.c | $(LIBDIR)
ifeq ($(TOOLCHAIN),ps2dev)
	$(CC) $(CFLAGS) $(VU0_PARITYFLAGS) -S $< -o $@.s
	sed -e 's/\bvf\([0-9][0-9]*\)/$$vf\1/g; s/\bACC\b/$$ACC/g; s/\bQ\b/$$Q/g' \
	    -e 's/#APP$$/#APP\n	.set noat/' \
	    -e 's/#NO_APP$$/	.set at\n#NO_APP/' \
	    $@.s | $(CROSS)as -64 -mabi=eabi -o $@ -
	rm -f $@.s
else
	$(CC) $(CFLAGS) $(VU0_PARITYFLAGS) -S $< -o $@.s
	sed -e 's/#APP$$/#APP\n	.set noat/' \
	    -e 's/#NO_APP$$/	.set at\n#NO_APP/' \
	    $@.s > $@.noat.s
	$(CC) $(CFLAGS) $(VU0_PARITYFLAGS) -c $@.noat.s -o $@
	rm -f $@.s $@.noat.s
endif

# Objects land in ee/lib/, sources are found by name in the per-library
# directories via VPATH.  libgraph.c is not built: it is the pre-split master
# implementation, kept for reference next to the graph0NN.c files that match
# the original library's one-function-per-object layout.  Same arrangement
# for libcdvd.c.
VPATH := ee/lib ee/src/lib/dma ee/src/lib/graph ee/src/lib/pad \
         ee/src/lib/pc ee/src/lib/kernl ee/src/lib/cdvd ee/src/lib/vu0 \
         ee/src/lib/dev

# C/C++ runtime startup objects (crt0 + .init/.fini brackets + ctor lists).
# The .ctors/.dtors machinery is only needed because gcc 2.9 emits
# _GLOBAL_$I*/_GLOBAL_$D* instead of .ctors entries; tools/ctorgen.sh
# collects them at link time (see the comment in ee/lib/crtbegin.s).
#
# crt0.o is byte-identical to the standard SDK's crt0 (same .text md5,
# symbols and relocations; verified against the SDK source assembled
# with cpp).  crt0_sky.o is the simulator flavour: FREESCE_SKY replaces
# the raw kernel syscalls with libkernl calls and `ei' with
# _freesce_EnableInt, for running under the SKY simulator which has no
# kernel.
CRTOBJS = $(LIBDIR)/crt0.o $(LIBDIR)/crti.o $(LIBDIR)/crtn.o \
          $(LIBDIR)/crtbegin.o $(LIBDIR)/crtend.o

CRTSKYOBJS = $(LIBDIR)/crt0_sky.o

$(LIBDIR)/crt0_sky.o: $(LIBDIR)/crt0.s | $(LIBDIR)
	$(CC) $(ASFLAGS) -DFREESCE_SKY -c $< -o $@

crt: $(CRTOBJS) $(CRTSKYOBJS)

# Kernel interface layer, one object per function (SCE's archive
# granularity) so links mixing freesce and another kernel library never
# pull two definitions of the same function.  Two flavours:
#   libkernl.a       = syscall wrappers (hardware / SCE contract)
#   libkernl_sky.a   = FREESCE_SKY_STUBS: no kernel on the SKY sim, so
#                      InitMainThread returns the fixed sim stack,
#                      Exit becomes break 0xffff0, ei becomes a no-op
# The Makefile always builds the crt and libkernl objects alongside the
# libraries; install both flavours (see `make install` / SDK layout).
KERNLFUNCS = InitMainThread InitHeap initsys EnableInt \
             diei \
             _EnableIntc _DisableIntc _EnableDmac _DisableDmac \
             _iEnableIntc _iDisableIntc _iEnableDmac _iDisableDmac \
             _iRotateThreadReadyQueue \
             _iWakeupThread _iSuspendThread \
             intr thread sceSifStopDma QueryIntrContext \
             deci2 tty padstub eeloadfile cache iopheap \
             filestub glue iopreset tlbfunc tlbtrap \
             klib sifcmd sifrpc kprintf \
             libosd exit

# 48 of klib.o's 137 (2.0) names used to be separate per-function files
# here.  29 were byte-identical 1.0 syscalls, absorbed into klib.c when
# the 1.0 milestone landed (deleted: AddDmacHandler AddIntcHandler
# CreateSema Deci2Call DeleteSema Exit ExitThread GetThreadId GsGetIMR
# GsPutIMR PollSema RemoveDmacHandler RemoveIntcHandler SetGsCrt SetHeap
# SignalSema SleepThread WaitSema WakeupThread iPollSema iSignalSema
# isceSifSetDChain isceSifSetDma print sceSifDmaStat sceSifGetReg
# sceSifSetDChain sceSifSetDma sceSifSetReg -- git history has them if
# needed).  6 more (AddIntcHandler2 AddDmacHandler2 EndOfHeap
# SetVSyncFlag iGsPutIMR isceSifDmaStat), pre-RE convenience splits
# from freesce's initial import rather than Milestone 1.5 decisions,
# were absorbed the same way when klib.c was rebuilt for 2.0 (also
# deleted, also in git history).  klibinfo20.c (the __ps2_klibinfo__
# link shim eeloadfile.o needs) moved in at the same time and was
# deleted too, now that klib.c is 2.0-vintage and owns that symbol for
# real.  SyncDCache/iSyncDCache are 2 more: klib.c no longer defines
# them at all (see klib.c's own header comment) -- cache.c ships real
# 2.0-vintage implementations instead (Milestone 1.5), and the real 2.0
# klib.o's own raw table drops these two slots entirely.  EnableIntc/
# DisableIntc/EnableDmac/DisableDmac/SetAlarm/ReleaseAlarm and their six
# i-variants (12 more) moved the same way to intr.c, and
# iRotateThreadReadyQueue/iWakeupThread (2 more) to thread.c -- both
# brand-new Milestone 1.5 members, whose raw underscore-prefixed syscall
# slots are now their own tiny KERNLFUNCS members too (_EnableIntc.c
# etc.) rather than living inside klib.c, even though the real 2.0
# klib.o still carries them (as _EnableIntc etc., confirmed via ee-nm) --
# a deliberate Milestone 1.5 split, unlike the 6 convenience ones above,
# so klib.c does not re-absorb these 14.  One more, slot 107 (1.0's
# still-unnamed RFU107), is 2.0's sceSifStopDma -- a plain raw syscall
# with no DIntr/EIntr wrapper needed, so it moved whole to its own tiny
# member (sceSifStopDma.c) rather than an underscore-prefixed pair, also
# a deliberate Milestone 1.5 split klib.c does not re-absorb.  Only
# iFlushCache/FlushCache (2 names) still have genuinely different,
# later-SDK behaviour (a differently-numbered syscall) and stay parked
# in ee/src/lib/kernl/2.4-forward/ -- not built, not in VPATH, kept as
# reference for the 2.4 diff-forward milestone.  See that directory's
# README.md and issues.txt #18.
#
# 2.4 diff-forward (Milestone 2, in progress): SetAlarm/ReleaseAlarm/
# iSetAlarm/iReleaseAlarm reverse the 2.0 split above -- confirmed
# absent from the real 2.4 intr.o, so their DIntr/EIntr-bracketed
# wrapper is gone; the real 2.4 klib.o carries them directly again, as
# plain raw slots under new syscall numbers (252/253/-254/-255, not
# 24/25/-30/-31).  _SetAlarm/_ReleaseAlarm/_iSetAlarm/_iReleaseAlarm
# (4 of the 14 "deliberate Milestone 1.5 split" members above) are
# retired here as a result -- git history has them -- and klib.c
# re-absorbs the four public names instead.  See klib.c's and intr.c's
# own header comments.  In the other direction: klib.o's own
# `iSuspendThread` raw slot (-56) renames to `_iSuspendThread` at 2.4,
# growing the "14 deliberate split" members above to 15 -- thread.o
# gains a real public iSuspendThread wrapper (a THIRD command alongside
# WakeupThread/RotateThreadReadyQueue in its shared ring-buffered defer
# queue, see thread.c's own header comment), so the raw slot moves out
# to its own tiny member, _iSuspendThread.c, same split as
# _iWakeupThread.c/_iRotateThreadReadyQueue.c.  DIntr.c/EIntr.c (two
# pre-2.4 freesce convenience members -- the real 2.0 archive has no
# DIntr/EIntr at all) merged into diei.c when the real 2.4 diei.o
# member landed; see diei.c's own header comment.

KERNLOBJS    = $(addprefix $(LIBDIR)/,$(addsuffix .o,$(KERNLFUNCS)))
KERNLSKYOBJS = $(addprefix $(LIBDIR)/sky_,$(addsuffix .o,$(KERNLFUNCS)))

$(LIBDIR)/sky_%.o: %.c | $(LIBDIR)
	$(CC) $(CFLAGS) -DFREESCE_SKY_STUBS -c $< -o $@

# tlbtrap.s is the only .s-sourced KERNLFUNCS member: no FREESCE_SKY_
# STUBS branch (it has no C preprocessor conditionals at all), built
# identically for both archives -- SetTLBHandler/SetDebugHandler's own
# SKY stubs (see tlbfunc.c) never reference these vectors, so nothing
# on the SKY side actually calls into this object, but it still needs
# to exist to satisfy libkernl_sky.a's uniform per-member build rule.
$(LIBDIR)/sky_%.o: %.s | $(LIBDIR)
	$(CC) $(ASFLAGS) -DFREESCE_SKY_STUBS -c $< -o $@


$(LIBDIR)/libkernl.a: $(KERNLOBJS)
	rm -f $@
	$(AR) r $@ $(KERNLOBJS)

$(LIBDIR)/libkernl_sky.a: $(KERNLSKYOBJS)
	rm -f $@
	$(AR) r $@ $(KERNLSKYOBJS)

# -G0 for the cdvd objects lives in the shared SCE CFLAGS above.

$(LIBDIR)/%.o: %.c | $(LIBDIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIBDIR)/%.o: %.s | $(LIBDIR)
	$(CC) $(ASFLAGS) -c $< -o $@

$(LIBDIR):
	mkdir -p $(LIBDIR)

clean:
	rm -f $(LIBDIR)/*.o $(LIBDIR)/*.a
	rm -rf $(LIBDIR)/irxtest

# --- From-scratch flow (./build.sh && ./install.sh, then these):
# `make libs` builds the libraries against the INSTALLED toolchain and
# installs them into the prefix; `make test` re-runs the regression
# suite + audits against the installed SDK.  Both use the default
# (freesce) toolchain -- the prefix's own ee-gcc -- so the post-install
# build is always the self-contained parity build.  src/ is fetched by
# build.sh; without it the test suite is skipped.
SDKSRC ?= src

# --- IOP module acceptance -------------------------------------------
# iopfixup writes a binary format we have a real reference for, so its
# acceptance test is a comparison, not an opinion.  Four steps, in this
# order, because the last one is worthless without the first three:
#
#   1. --selftest breaks a known-good module once per invariant and
#      requires every one to be rejected.  An invariant that has never
#      been observed to fail is not evidence (REVERSING.md 1.11).
#   2. run the checker on SCE's own module: the invariants have to hold
#      for the format as SCE writes it, or they are our invariants and
#      not the format's.
#   3. run it over EVERY SCE-built module on the machine.  One reference
#      cannot separate two formulas that agree on it -- three .iopmod
#      formulas were fitted to cdstream.irx alone and the checker failed
#      on all 58 SDK modules the first time it saw them (REVERSING.md 9a).
#   4. only then, build tinymod.c with the installed IOP toolchain and
#      check what WE produced.
#
# Step 4 needs just the freesce IOP toolchain (tinymod imports nothing).
# Steps 1-3 need local SCE-built modules, which are not part of the free
# tree; both are skipped when absent.
IRXREF ?= $(firstword $(wildcard /u/aap/src/regta/iop/cdstream.irx))
IRXCORPUS ?= $(wildcard /usr/local/sce/iop/modules/*.irx)
IOPGCC ?= $(firstword $(wildcard $(FSDK)/iop/gcc/bin/iop-gcc))
IRXCHECK := python3 iop/tools/irxcheck.py

.PHONY: libs test check-irx

check-irx:
ifeq ($(IRXREF),)
	@echo "check-irx: no SCE reference module (set IRXREF=path/to/x.irx);"
	@echo "           skipping calibration -- self-consistency only"
else
	$(IRXCHECK) --selftest $(IRXREF)
	$(IRXCHECK) $(IRXREF)
endif
ifeq ($(IRXCORPUS),)
	@echo "check-irx: no SCE module corpus (/usr/local/sce/iop/modules);"
	@echo "           skipping the multi-reference calibration"
else
	@pass=0; fail=0; \
	for f in $(IRXCORPUS); do \
		if out=$$($(IRXCHECK) "$$f" 2>&1); then pass=$$((pass+1)); else \
			fail=$$((fail+1)); \
			echo "  FAIL $$(basename $$f): $$(echo "$$out" | \
				grep -E 'FAIL|Error' | head -1)"; \
		fi; \
	done; \
	echo "corpus: $$pass passed, $$fail failed"; \
	[ $$fail -eq 0 ]
endif
ifeq ($(IOPGCC),)
	@echo "check-irx: no IOP toolchain at $(FSDK)/iop (run ./build.sh); skipping"
else
	@mkdir -p $(LIBDIR)/irxtest
	# iop/tools first: this tests the module tools in the tree, not the
	# copy install.sh last pushed to the prefix (they drift, and the
	# tree is what is under review)
	PATH="$(CURDIR)/iop/tools:$(FSDK)/iop/gcc/bin:$$PATH" sh -c ' \
		cd $(LIBDIR)/irxtest && \
		iop-gcc -G0 -O2 -c $(CURDIR)/iop/tools/tests/tinymod.c -o tinymod.o && \
		iop-gcc -nostdlib -e start -G0 tinymod.o -o tinymod.irx'
	$(IRXCHECK) $(LIBDIR)/irxtest/tinymod.irx
endif

libs:
	+$(MAKE) FSDK="$(FSDK)" all
	mkdir -p "$(FSDK)/ee/lib" "$(FSDK)/ee/include"
	cp $(LIBDIR)/*.a $(LIBDIR)/crt*.o $(LIBDIR)/app.cmd "$(FSDK)/ee/lib/"
	# skip headers already in place through a dev symlink (cp refuses
	# to copy a file onto itself)
	@for h in ee/include/*.h; do \
		[ "$$h" -ef "$(FSDK)/ee/include/$${h##*/}" ] || cp "$$h" "$(FSDK)/ee/include/"; \
	done
	@echo "freesce libraries installed into $(FSDK)/ee"

test: libs check-irx
	@if [ ! -d "$(SDKSRC)/sky/tests" ]; then \
		echo "test: $(SDKSRC)/sky not present (run ./build.sh once); skipping"; \
		exit 0; \
	fi
	PATH="$(FSDK)/ee/gcc/bin:$$PATH" \
		sh -c 'cd "$(SDKSRC)/sky/tests" && ./run-all.sh "$(FSDK)/ee/gcc/bin/ee-run"'
	PATH="$(FSDK)/ee/gcc/bin:$$PATH" \
		sh -c 'cd "$(SDKSRC)/sky/tests/t5_crt" && \
			F="$(FSDK)/ee/lib" CTORGEN="$(FSDK)/ee/bin/ctorgen" \
			NM=ee-nm ./t5.sh'
	@if [ -d "$(FSDK)/ee/sample/sky/hello" ]; then \
		PATH="$(FSDK)/ee/gcc/bin:$$PATH" \
			sh -c 'cd "$(FSDK)/ee/sample/sky/hello" && make clean >/dev/null && \
				make F="$(FSDK)/ee/lib" SIM="$(FSDK)/ee/gcc/bin/ee-run" run'; \
	fi

# Byte-parity check for the 1.0-libkernl members (the padstub family).
# Builds the member with the genuine 1.0 builder (2.9-ee-990721 from
# EB-S8220) and diffs it function-by-function against the DTL-S12000
# reference objects.  Point PARITYREF at the extracted 1.0 archive.
# PARITYREF20 is the same idea for the 2.0-vintage members landed so
# far (eeloadfile.o, cache.o, iopheap.o, deci2.o, tty.o, glue.o,
# filestub.o, intr.o, thread.o, iopreset.o, tlbfunc.o, tlbtrap.o,
# kprintf.o, sifcmd.o, sifrpc.o, klib.o -- Milestone 1.5): extracted
# from DTL-S12010.
PARITYCC ?= /u/aap/lib/ps2/EB-S8220/sce/ee/gcc/bin/ee-gcc
PARITYREF ?= /u/aap/fun/toolps2/libdev-ref/kernl10
PARITYREF20 ?= /u/aap/fun/toolps2/libdev-ref/kernl20
# kprintf.o is the only libkernl member using C varargs, so it's the
# first to expose a real 990721-vs-991111 codegen delta (dropped FP
# shadow-arg save, tail-call shape) -- 2.0's kprintf.o byte-matches
# 991111, not 990721.  Consistent with 2.0's disc (Aug 2000) postdating
# 1.0's 990721 builder (Jul 1999): SCE's own build environment had
# moved on by 2.0.  See "Milestone 1.5 kprintf.o RESULTS" in
# LIBKERNL-PLAN.md.
PARITYCC20B ?= /usr/local/freesce/ee/gcc/bin/ee-gcc

kernl-check:
	python3 scripts/memberdiff.py $(PARITYREF)/padstub.o ee/src/lib/kernl/padstub.c
	python3 scripts/memberdiff.py $(PARITYREF20)/eeloadfile.o ee/src/lib/kernl/eeloadfile.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/cache.o ee/src/lib/kernl/cache.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/iopheap.o ee/src/lib/kernl/iopheap.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/filestub.o ee/src/lib/kernl/filestub.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/tty.o ee/src/lib/kernl/tty.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/deci2.o ee/src/lib/kernl/deci2.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/glue.o ee/src/lib/kernl/glue.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/intr.o ee/src/lib/kernl/intr.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/thread.o ee/src/lib/kernl/thread.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/iopreset.o ee/src/lib/kernl/iopreset.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/tlbfunc.o ee/src/lib/kernl/tlbfunc.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/tlbtrap.o ee/src/lib/kernl/tlbtrap.s -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/klib.o ee/src/lib/kernl/klib.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/sifcmd.o ee/src/lib/kernl/sifcmd.c -I ee/include
	python3 scripts/memberdiff.py $(PARITYREF20)/sifrpc.o ee/src/lib/kernl/sifrpc.c -I ee/include
	KERNL_CC=$(PARITYCC20B) python3 scripts/memberdiff.py $(PARITYREF20)/kprintf.o ee/src/lib/kernl/kprintf.c -I ee/include

.PHONY: all clean headers crt libs test check-irx kernl-check
