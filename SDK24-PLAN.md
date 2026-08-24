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

## Per-library status

### libgraph -- small, already fully scoped

31 members total. Comparing the 3.0.3 content already in the tree
against the 2.4 reference object-by-object: **28 of 31 members are
already byte-identical to 2.4** (`graph003`, `graph008`, `graph012`,
`graph015`, `graph017`, `graph019`, `graph029-031`, and everything not
listed as differing below) -- nothing to do. Only **3 need real work**:
`graph001.o`, `graph002.o`, `graph018.o` (all three differ across
2.0/2.4/3.0.3 pairwise, confirmed via extracted-object md5sum, not
archive-level `cmp`). Cheapest real target in this whole plan.

### libpc -- tiny, already diffed down to the instruction level

2 functions, 1 member (`libpc.o`). Confirmed genuinely different
between 2.4 and 3.0.3 (not just ar-timestamp noise) via
`objdump -d` diff:

- `scePcStart` (2.4, 0x44 bytes -> 3.0.3, 0x48 bytes): 3.0.3 adds a
  real early-exit check (`beqz v1,3c`) that skips straight past the
  `di`/spin-wait when the status bit is already set -- 2.4 always
  spins through the wait at least once. Also gains a `sync.p` right
  before the final `eret`, matching the verified-disable-bracket
  pattern already used elsewhere in the tree (cache.c, tty.c, glue.c).
  Both are real behavioural changes, not register-allocation residue.
- `scePcStop`: identical logic, just relocated (its offset shifts by
  exactly `scePcStart`'s size delta, 0x10 bytes).

Effectively pre-scoped down to "add the early-exit branch + the
`sync.p`" -- close to ready to implement directly.

### libdma -- real diff, not yet broken down further

43 functions, 2 members (`libdma.o`, `libdma_defence.o` -- currently
`.o`-identical in name only; `libdma_erxexport.o`/`libdma_entry.o`
round out the archive). Confirmed the whole-object content differs
between 2.4 and 3.0.3 (real disassembly diff, not archive noise), same
function set (no adds/drops). Needs the standard `memberdiff.py`-driven
member scoping pass before landing -- not attempted yet.

### libpad -- small, one real structural change identified

SDK 1.0 has no `libpad.a` at all. 2.0 and 2.4 both ship a single flat
`libpad.o` member. **3.0.3 splits it into three members**: `libpad.o`,
`libpad_entry.o`, `erxexport.o` -- the same entry/erxexport split every
other library here already has, arriving late for libpad specifically.
Backporting to 2.4 means re-merging entry/erxexport concerns back into
one flat object, matching 2.4's real shape -- plus whatever function-
body differences the merge doesn't already explain (not yet diffed).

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

1. **libpc** -- 2 functions, already diffed to the instruction level above.
2. **libgraph** -- 3 of 31 members (`graph001`, `graph002`, `graph018`).
3. **libkernl's free wins** -- confirm the 7 already-landed members that
   carry through unchanged, then build the 3 new members that are
   already 3.0.3-identical (`alarm.o`, `libosd.o`, `exit.o`) once --
   see `LIBKERNL-PLAN.md`'s Milestone 2 table.
4. **libpad** -- one structural merge (undo the entry/erxexport split)
   plus whatever body diff remains.
5. **libdma** -- needs a real `memberdiff.py` pass first, 43 functions
   across 2 members.
6. **libkernl's remaining 12** -- the bulk of Milestone 2, same
   difficulty class as the 1.0-to-2.0 carryovers.
7. **libvu0** -- fresh build, 42 functions, no prior art to start from.
8. **libcdvd** -- fresh scoping pass first (51 members, real growth to
   3.0.3, the open cdvd051-069 question above), then reconstruction.

## Working directories

- `~/src/freesce` -- `sdk-3.0.3` (the current "everything already at
  3.0.3 except libkernl" branch).
- `~/src/freesce_24` -- `sdk-2.4`, dedicated worktree for this effort.
- `~/src/freesce-docs` -- `docs`, this file and `LIBKERNL-PLAN.md` live
  here; check it out alongside whichever source worktree is active.
