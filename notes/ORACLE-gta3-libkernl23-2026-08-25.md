# ORACLE: gta3 as a libkernl 2.3 reference — 2026-08-25

## The question

GTA3 (SLES_503.30) is known to link SDK 2.3 and ships **unstripped**
(full `.symtab`, no FILE symbols but every FUNC has its real name).
Vice City (SLES_510.61) links SDK 2.4.1 but ships **fully stripped**
(0 symtab entries). `/usr/local/sce_24`'s `libkernl.a` is mislabeled —
it's actually 2.5.1 (confirmed by archive granularity: 22 merged
members like `klib.o`/`initsys.o`/`diei.o`, vs. the one-function-per-.o
shape freesce's own 2.4 reconstruction uses). Before leaning on gta3
as a symbol/byte oracle for reconstructing libkernl 2.3 (and later
signature-matching into VC's stripped 2.4.1), aap asked: is gta3's
libkernl actually complete, i.e. do all the `.o` members show up?

## Method

Diffed every defined function symbol out of freesce_24's already-built
`ee/lib/libkernl.a` (37 members, one function per `.o`, matching real
SCE archive granularity — see `LIBKERNL-PLAN.md`) against gta3's full
symbol table.

```
ar t ~/src/freesce_24/ee/lib/libkernl.a          # 37 members
nm --defined-only -g <member>.o                   # per-member symbol list
nm --defined-only ~/src/ps2rev/elfs/gta3__SLES_503.30 | awk '{print $3}' | sort -u
                                                   # 20215 symtab entries, 12073 unique names
```

264 total symbols across the 37 members.

## Headline result: 238/264 symbols present, 28/34 *real* modules 100%

Three of the 37 members don't count as real archive members at all —
freesce's own `crt0.s` header comment says `InitMainThread`, `InitHeap`
and `ei` (`EnableInt.o`, symbol `_freesce_EnableInt`) are raw syscalls /
the `ei` instruction **inlined directly into crt0.s** on real hardware,
never `jal`'d as separate library calls. Confirmed: neither name (nor
any variant) appears in gta3 under any spelling — expected, not a gap.

Of the remaining 34 real, independently-linkable members:

| module | found | note |
|---|---|---|
| InitSys.o … libosd.o (28 modules) | **100%** | see full list below |
| `intr.o` | 8/9 | `QueryIntrContext` missing — **false negative, see below** |
| `klib.o` | 124/126 | missing `_InitTLB`, `print` |
| `padstub.o` | 0/5 | unused — gta3 uses `libpad.a`'s `scePadInit`/`scePadRead`/etc instead |
| `tlbfunc.o` | 0/13 | unused — TLB/debug-handler subsystem |
| `tlbtrap.o` | 0/4 | unused — same TLB subsystem |
| `libosd.o` | 0/1 (`InitExecPS2`) | unused — OSD browser-launcher, irrelevant to a shipped game |

Fully-present 28: `InitSys.o`, `DIntr.o`, `EIntr.o`, `_EnableIntc.o`,
`_DisableIntc.o`, `_EnableDmac.o`, `_DisableDmac.o`, `_iEnableIntc.o`,
`_iDisableIntc.o`, `_iEnableDmac.o`, `_iDisableDmac.o`,
`_iRotateThreadReadyQueue.o`, `_iWakeupThread.o`, `_iSuspendThread.o`,
`thread.o`, `sceSifStopDma.o`, `deci2.o`, `tty.o`, `eeloadfile.o`,
`cache.o`, `iopheap.o`, `filestub.o`, `glue.o`, `iopreset.o`,
`sifcmd.o`, `sifrpc.o`, `kprintf.o`, `alarm.o`.

## `QueryIntrContext` is not actually missing — it was never a symbol

Disassembled gta3's `EnableIntc`/`DisableIntc`/`EnableDmac`/`DisableDmac`
(`0x113dc8`–`0x113efc`, all four exactly **104 bytes**, byte-identical
in size to freesce's own build of the same four functions):

```
00113dc8 <DisableIntc>:
  ...
  113ddc: mfc0  s0,$12
  113de0: lui   v0,0x1
  113de4: and   s0,s0,v0        ; EIE-bit check, inlined
  113de8: beqz  s0,113df8
  ...
  113df0: jal   11b430 <DIntr>
  113df8: jal   1130f0 <_DisableIntc>
  ...
```

The `mfc0 $12 / and 0x10000` check freesce's `QueryIntrContext.o`
implements as a separate 16-byte `jal`'d function is inlined directly
at all four call sites in the real object. Since the caller sizes match
freesce's reconstruction exactly even with the inlining, this isn't a
codegen-drift case — `QueryIntrContext` was **never a standalone
archive member** in the real SDK; it's a static/inline helper local to
`intr.c`. **Actionable for the reconstruction:** freesce's `intr.o`
currently `jal`s a real `QueryIntrContext` — functionally correct, not
byte-exact. A `memberdiff.py` run against a real `intr.o` oracle should
flag exactly this once one exists for 2.x.

## Caveat

Static linking only pulls in `.o`s a game actually references — a
missing symbol proves "not linked into this binary," not "absent from
the 2.3 archive." All four real gaps have a plausible unused-in-retail
explanation (see table), which is reassuring but not proof the archive
itself only had 34 members minus those. `_InitTLB` tracks with
`tlbfunc.o`/`tlbtrap.o` being wholly unused; `print` (klib.o) is
presumably shadowed by `kprintf`/`scePrintf` in every path gta3
exercises.

## Bottom line

gta3 is a strong byte-level oracle for the bulk of libkernl 2.3 —
every module a retail game plausibly touches is present, and where
checked (the four `intr.o` wrapper sizes) it's byte-plausible against
freesce's own reconstruction. Not usable, by itself, for: `padstub.o`,
`tlbfunc.o`, `tlbtrap.o`, `libosd.o`, or byte-exact `intr.o` (need a
real oracle object, not gta3's inlined variant). Next: aap is looking
for other titles carrying 2.4 symbols, both to fill those 4 gaps and to
build a genuine 2.4 oracle (gta3 is 2.3, one vintage back) — and,
longer-term, to use gta3/whatever-2.4-title-turns-up as known-good
address/size signatures for identifying functions in VC's stripped
2.4.1 binary.

## Files

- Oracle: `~/src/ps2rev/elfs/gta3__SLES_503.30` (unstripped, 20215
  `.symtab` entries), `gtavc__SLES_510.61` (stripped, 0 entries, kept
  alongside for when a signature-matching pass starts)
- Reference member list/symbols: `~/src/freesce_24/ee/lib/libkernl.a`
  (freesce's own 2.4-granularity reconstruction, 37 members)
