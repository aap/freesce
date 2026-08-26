# sdk-2.4 convergence plan

Scoped 2026-08-24, alongside setting up the `sdk-2.4` branch and its
dedicated worktree (`~/src/freesce_24`). No RE work has landed yet --
this is scoping only, so the actual work can start any time without
re-deriving where things stand.

## Why 2.4

freesce's libraries currently sit at two different SDK vintages:
libkernl at 2.0 (Milestone 1.5, done), everything else (libgraph,
libdma, libpc, libpad, libcdvd) at 3.0.3. `sdk-2.4` is the branch where
those two fronts meet: libkernl evolves **forward** from 2.0, the
other libraries evolve **backward** from 3.0.3, and both are one hop
away rather than several. The result is meant to be the first fairly
complete, working SDK vintage against freesce's own compiler -- see
`README.md`'s "Branches" table for the full topology and priority
rationale.

libkernl's own part of this is Milestone 2, tracked in
`LIBKERNL-PLAN.md`'s "STATUS TABLE — SDK 2.4 / Milestone 2" section
(scoped the same day as this file). Summary: 22 members, 10 already
byte-identical to 3.0.3 (7 of those already landed at 2.0 and need no
new work at all), 12 need real diff-forward work.

This file covers the other five: libgraph, libdma, libpc, libpad,
libcdvd, libvu0 -- all backward-diffed from the 3.0.3 content already
on `sdk-3.0.3`, using the same four reference discs libkernl's own
track uses:

- SDK 1.0: `/u/aap/lib/ps2/DTL-S12000/sce/ee/lib`
- SDK 2.0: `/u/aap/lib/ps2/DTL-S12010/sce/ee/lib`
- SDK 2.4: `/usr/local/sce_24/ee/lib` (mixed tree, see SDK-HISTORY.md caveat)
- SDK 3.0.3: `/usr/local/sce/ee/lib`

**Methodology note, learned scoping this:** don't `cmp` two `.a`
archive files directly to check whether a member is unchanged between
vintages -- `ar`'s per-member header embeds a timestamp, so two
archives holding byte-identical object content still differ at the
archive level (around byte 25-27 into the first member header, always
a false positive). Extract with `ar p <archive> <member> > file` and
compare the extracted object files instead. This tripped up an earlier
pass of this same scoping work and produced a wrong "libvu0's 2.0 and
2.4 content is probably identical" claim (they're actually the same
*size*, 14578B, but genuinely different content from byte 277 on) --
corrected below.

## Progress and corrections (2026-08-24, session 2)

Landed on `sdk-2.4`: `libpc` (66792d4) and `libgraph`'s `graph001`/
`graph002` (baabee2). Two corrections to this file's original scoping,
found while landing those, that change the estimate for everything
still below:

**Finding: the ERX dynamic-module table doesn't exist at 2.4 for ANY of
these libraries, not just libpad.** Confirmed via `ar t` against
`/usr/local/sce_24/ee/lib/*.a`: `libpc.a`, `libgraph.a`, `libdma.a`,
`libpad.a`, `libcdvd.a` **all** ship without their `*_entry.o`/
`erxexport.o` pair at 2.4 -- 3.0.3 is where the whole ERX
relocatable-module feature was added, across the board, not a
per-library thing. (`libdma.a` is the one exception with structure at
2.4: it already has `defence.o` there, just not `libdma_entry.o`/
`erxexport.o`.) Every remaining library in this plan needs the same
treatment libpc/libgraph just got: drop the two ERX source files,
trim the archive's `OBJS` list, add `rm -f $@` before the `$(AR) r`
(stale members don't get removed by `ar r` alone -- see
[[freesce-re-method]]), and comment out the corresponding
`*GetErxEntries` header prototype. libpad's "arriving late... for
libpad specifically" framing below was wrong to single it out; it's
the same across-the-board gap.

**Finding: "N members need work" undersold how much work per member.**
`scePcStart`'s real diff wasn't just "add the early-exit branch + a
`sync.p`" -- 2.4 also never saves/restores the caller's EIE bit (the
final OR force-*sets* it unconditionally instead of restoring what was
saved), a real behavioural bug/feature difference beyond the branch
shape. And `graph018.o`'s `sceGsExecStoreImage` (~400 instructions)
is NOT a small delta: compiled against the real SDK-2.4 `ee-gcc`
(2.96-ee-001003-1 -- it runs natively here, no VM needed, see
[[ps2-re-objdump-works-on-host]] for how) its register allocation and
stack frame diverge from the current 3.0.3-derived source from the
very first instruction. Treat it as a from-scratch reconstruction,
same difficulty class as `libkernl`'s remaining 12, not a quick diff.
`graph001`/`graph002` themselves needed zero source change beyond
`graph001`'s version string -- their `.text` is 100% identical between
2.4 and 3.0.3, carried forward unchanged (same "old objects ride along
across releases" pattern already known from kprintf.o's 991111-vs-
990721 finding).

**Tooling, useful for every library below:** the real SDK-vintage
`ee-gcc` binaries (2.4's own 2.96-ee-001003-1, 3.0.3's own
3.2-ee-040921, plus the already-known 990721/991111 2.9-family ones)
all run natively on this host now -- see
[[ps2-re-objdump-works-on-host]] for the `-B<scratchdir>` fix needed
for the missing plain `as`/`ld`. But reach for a member's *own*
archive's vintage compiler only for content that actually differs
between vintages (confirm with extracted-object diff first) -- for an
unchanged carryover, the already-established ~2.9-era parity compiler
this project uses elsewhere remains the right tool; the real 2.96
compiler does NOT reproduce graph001/graph002's reference bytes
either, because those two carry forward from an even older
compilation.

## Per-library status

### libgraph -- 2 of 3 landed, 1 re-scoped up

31 members total. Comparing the 3.0.3 content already in the tree
against the 2.4 reference object-by-object: **28 of 31 members are
already byte-identical to 2.4** (`graph003`, `graph008`, `graph012`,
`graph015`, `graph017`, `graph019`, `graph029-031`, and everything not
listed as differing below) -- nothing to do. Only **3 differ**:
`graph001.o`, `graph002.o`, `graph018.o` (confirmed via extracted-object
md5sum, not archive-level `cmp`). **DONE (baabee2):** `graph001`
(version-string-only fix, `.text` already identical) and `graph002`
(zero change needed, already identical -- the differing md5sum was
gcc's internal static-name counter, not real content). **Still open:**
`graph018.o`'s `sceGsExecStoreImage`, re-scoped up to a real
~400-instruction reconstruction -- see the correction above. ERX module
(`graph_erxexport.o`/`libgraph_entry.o`) dropped for the whole library,
also landed.

### libpc -- DONE (66792d4)

2 functions, 1 member (`libpc.o`). Landed:

- `scePcStart`: 3.0.3 adds a real early-exit check (`beqz v1,3c`) that
  skips straight past the `di`/spin-wait when the status bit is already
  set -- 2.4 always spins through the wait at least once -- AND never
  saves/restores the caller's EIE bit at all, where 3.0.3 does (2.4's
  final OR unconditionally force-*sets* EIE instead of restoring the
  saved value, a real behavioural difference the original scoping pass
  missed). Also gains a `sync.p` right before the final `eret`.
- `scePcStop`: identical logic, just relocated (its offset shifts by
  exactly `scePcStart`'s size delta, 0x10 bytes) -- no source change.

Verified byte-exact by compiling through the local ps2dev toolchain
and diffing instruction bytes against the extracted 2.4 reference
(pure hand-written asm, so any compiler reproduces it -- see
[[freesce-re-method]]). ERX module (`libpc_defence.o` stays --
`scePcGetCounter0/1` are genuinely inline either way -- but
`libpc_erxexport.o`/`libpc_entry.o` go) dropped too.

### libdma -- real diff, not yet broken down further; ERX drop is free

43 functions, 2 members (`libdma.o`, `libdma_defence.o` -- currently
`.o`-identical in name only; `libdma_erxexport.o`/`libdma_entry.o`
round out the 3.0.3 archive but don't exist at 2.4, confirmed via
`ar t` -- same ERX-module gap as every other library here, see the
finding above). Confirmed `libdma.o`'s whole-object content differs
between 2.4 and 3.0.3 (real disassembly diff, not archive noise), same
function set (no adds/drops). `defence.o` already exists at 2.4 (unlike
libpad's, see below) so it isn't part of this gap -- diff it
separately. The ERX-module drop itself (same treatment as libpc/
libgraph: trim `DMAOBJS`, `rm -f` before `ar r`, comment out the header
prototype) is a free few minutes; the real 43-function body diff needs
the standard `memberdiff.py`-driven member scoping pass -- not
attempted yet.

### libpad -- small; the "structural change" IS the ERX-module gap

SDK 1.0 has no `libpad.a` at all. 2.0 and 2.4 both ship a single flat
`libpad.o` member (confirmed via `ar t`: no `libpad_entry.o`/
`erxexport.o` at 2.4 either). **3.0.3 splits it into three members**:
`libpad.o`, `libpad_entry.o`, `erxexport.o` -- this is the same
across-the-board ERX-module addition every other library here has, not
a libpad-specific split (correcting this file's original framing).
Backporting to 2.4 means the same treatment libpc/libgraph just got:
drop `libpad_entry.o`/`erxexport.o` from `PADOBJS`, `rm -f` before
`ar r`, comment out `scePadGetErxEntries` (or whatever it's actually
named -- not yet checked) in the header -- plus whatever `libpad.o`
function-body differences remain once that's done (not yet diffed).

### libcdvd -- needs its own scoping pass, real growth 2.4->3.0.3

Doesn't exist at all at SDK 1.0. **2.0 ships a single monolithic
`eecdvd.o`**, structurally incompatible with the split `cdvd0NN.c`
layout freesce (and 2.4/3.0.3) use -- out of scope for `sdk-2.4`,
deferred indefinitely (would need its own from-scratch reconstruction
against a completely different shape). **2.4 has 51 archive members;
3.0.3 has 73** (`"PsIIlibcdvd 2530"` vs `"PsIIlibcdvd 3000"` version
strings, confirmed) -- real growth of 22 members between 2.4 and 3.0.3,
not a renumbering. freesce's current cdvd sources (28 `.c` files,
numbered up to `cdvd048`) don't map 1:1 onto either archive's member
count, so this needs its own "STATUS TABLE" scoping pass the way
Milestone 1.5 got one before any landing started -- not attempted yet.
Open question worth resolving early in that pass: are 3.0.3's
`cdvd051`-`cdvd069` (absent from 2.4 and from freesce's current files)
something freesce deliberately doesn't cover, or a real gap?

### libvu0 -- nothing built yet at any vintage

41-46 functions depending on vintage (1.0: 46, 2.0/2.4: 42, 3.0.3: 43
across 3 objects instead of 1). **2.0's and 2.4's archives are the
same size (14578B) but NOT the same content** -- confirmed via
extracted-object `cmp`, differs from byte 277. Building against 2.0's
reference is not a free ride into 2.4; each vintage needs its own real
build. 2.4's reference (`/usr/local/sce_24/ee/lib/libvu0.a`, single
`libvu0.o`, 42 functions) is the one to build against here -- no prior
art anywhere in the tree to start from.

## Recommended work order

Roughly cheapest/highest-signal first, independent tasks so any of
these can be picked up standalone:

1. ~~**libpc**~~ -- DONE (66792d4): `scePcStart` backported (see the
   EIE-restore correction above), ERX module dropped.
2. ~~**libgraph, the easy two**~~ -- DONE (baabee2): `graph001`
   (version string only), `graph002` (no change needed), ERX module
   dropped for the whole library.
3. ~~**libkernl's free wins**~~ -- mostly DONE, with a correction:
   the "7 carryovers" claim was wrong (only `iopinfo.o`/`tlbtrap.o`
   were actually free, confirmed by real extracted-object diff; the
   other 5 moved to the diff-forward bucket). `alarm.o`/`libosd.o`
   landed (89eb25e), both EXACT except one accepted loop-residual
   apiece. `exit.o` did NOT land -- it depends on `klib.o` gaining 5
   new raw syscalls first, see `LIBKERNL-PLAN.md`'s "third correction".
~~4.~~ **libdma/libpad ERX drop** -- DONE (27ecd22), alongside libcdvd's.
5. **libpad's body diff** -- whatever remains once its ERX drop
   (already done) is accounted for; not yet diffed.
6. **libdma's body diff** -- the real 43-function `libdma.o`/
   `defence.o` diff; needs a `memberdiff.py` pass first, not attempted.
7. **libkernl's remaining 17** -- 15 diff-forward carryovers (corrected
   count) plus `diei.o`/`initsys.o` (from-scratch) plus `exit.o` (now
   coupled to `klib.o`, see above) -- the bulk of Milestone 2, same
   difficulty class as the 1.0-to-2.0 carryovers.
8. **libgraph's `graph018`** -- re-scoped up: a real ~400-instruction
   reconstruction (`sceGsExecStoreImage`), not a quick diff. Sized like
   one of the libkernl Milestone 2 members above.
9. **libvu0** -- fresh build, 42 functions, no prior art to start from.
10. **libcdvd** -- fresh scoping pass first (51 members, real growth to
    3.0.3, the open cdvd051-069 question above -- the ERX-module part
    of the gap is already done, see item 4), then reconstruction.

## Working directories

- `~/src/freesce` -- `sdk-3.0.3` (the current "everything already at
  3.0.3 except libkernl" branch).
- `~/src/freesce_24` -- `sdk-2.4`, dedicated worktree for this effort.
- `~/src/freesce-docs` -- `docs`, this file and `LIBKERNL-PLAN.md` live
  here; check it out alongside whichever source worktree is active.

## IOP side for the demoreel (2026-08-26, after the EE side ran)

What the built ELFs do today: `demoreel.elf` (host build) does NO IOP
reboot -- it loads `host0:/usr/local/sce/iop/modules/sio2man.irx` then
`padman.irx` (the 3.0.3 modules) onto whatever IOP kernel is already
up.  `demoreel_cd.elf` reboots with `cdrom0:\MODULES\IOPRP300.IMG`
(baked into the binary; `IOP_IMAGE_FILE` has no definition in the
current Makefile, so a fresh CD rebuild needs
`-DIOP_IMAGE_FILE='"IOPRP242.IMG"'` added).

The 2.4.2-vintage set, all on the DTL-S2324 disc under
`2.4.2/tlibs 2.4.2-1/sce/iop/modules/`: `sio2man.irx` (module version
2.5), `padman.irx` (4.3), and `ioprp242.img` (plus ioprp24/241).
Always load sio2man+padman as a matched pair from one directory.

Pad protocol compatibility, verified from the objects: libpad's ONLY
gate is padman's MAJOR version == 4 -- 2.4.2's padman is 4.3 and
3.0.3's is 4.34, so freesce's libpad accepts both.  The 2.4.2 EE
libpad.o's .text is BYTE-IDENTICAL to the sce_24 (2.5) one (only the
"PsIIlibpad 2410"/"2500" data blob differs), binds the same RPC ids
(0x80000100/0x80000101) and does the same version-4 check; 3.0.3 adds
only scePadSetDmaCallback/scePadSetFlushRate/_pad_intr_hdr on top.
So freesce's 3.0.3-shape libpad is a compatible superset of 2.4.2's
-- it works against either padman.

libcdvd: SCE changed only cdvd000.o (the init member) and cdvd021.o
(_sceCdSetTimeout) between 2.4.2 and the sce_24 disc -- 47/49 members
byte-identical, cdvdfsv bind ids (0x8000059x) stable -- so freesce's
3.0.3-shape libcdvd is compatible with a 2.4-era IOP for everything
the demoreel touches.  An honest-2.4.2 pass on libpad/libcdvd later
means: trim libpad's 3 extra functions + the version blob, and
backport cdvd000/cdvd021 -- small, well-scoped.

## First live run + the post-reboot SIF bug (2026-08-26, evening)

The CD boot chain runs END-TO-END in pcsx2 against the genuine 2.4.2
pieces: sceSifRebootIop(cdrom0:\MODULES\IOPRP242.IMG) -> SyncIop ->
InitRpc -> CdInit -> Mmode -> FsReset -> InitIopHeap ->
sceSifLoadModule of SIO2MAN.IRX + PADMAN.IRX (2.03/2.03 register).
The librw demoreel's CD build does the same.

Getting there found one REAL protocol bug (freesce_24 8513403), worth
remembering as a class: byte-similarity scores said sceSifInitCmd was
a plausible 0.58 "texture" residual, but the residual hid a semantic
difference -- the cold/post-reboot branch must NOT write
SIF_MAINADDR/MSFLG (the reference only waits for the IOP's SIFCMD
flag and reads SUBADDR) and must then send INIT_CMD (opt 0) carrying
the EE receive-buffer address; CHANGE_SADDR is ignored by a freshly
booted IOP, so the EE's announce handshake hung forever.  Debug
method that worked, reusable: pcsx2 runs headless (flatpak run
net.pcsx2.PCSX2 -batch -nogui -earlyconsolelog -logfile ... -elf
<elf> <iso>), freesce's kprintf goes to the EE SIO and shows up in
the pcsx2 log, and bisecting = swapping freesce members into a copy
of SCE's libkernl.a one at a time until the failure follows the
member.

Also confirmed live: SCE's 3.0.3 eeloadfile REFUSES the 2.4 loadfile
service (-SCE_EVERSIONMISS) where freesce's 2.4.2-exact _lf_version
accepts it -- version-matching the EE libraries to the IOPRP is not
theoretical.
