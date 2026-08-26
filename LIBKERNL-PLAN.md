# LIBKERNL — reconstruction plan (1.0-first, then diff-forward)

Agreed with aap 2026-08-16.  This file is the tracker: per-member status,
method, decisions.  Update as members land.

## Current state (read this first)

- **SDK 1.0 (DTL-S12000, 12 members): DONE.**  All 12 landed and
  integrated 2026-08-21.  Detail: "STATUS TABLE — SDK 1.0" below.
- **SDK 2.0 (DTL-S12010, 17 members) — Milestone 1.5, DONE.**  All 17
  real members reconstructed at 2.0 vintage (plus the empty `iopinfo.o`
  placeholder, which needs no work): `eeloadfile.o`
  (landed 2026-08-21, unblocking librw's `sceSifLoadModule`), `cache.o`
  (landed 2026-08-21, real SyncDCache/InvalidDCache + i-variants,
  superseding 1.0's two syscall-slot stand-ins of the same names),
  `iopheap.o` (landed 2026-08-21, first *carryover* member rebuilt at
  2.0's shape: bind-guards added to Free/Load, all `printf` debug
  output removed, `sceSifInitIopHeap` now returns int instead of void
  and no longer hangs on bind failure), `deci2.o` (landed 2026-08-21,
  second carryover, 100% byte-exact: only `sceDeci2Open` changed,
  gaining a real work-area pointer 1.0 never had), `tty.o` (landed
  2026-08-21, third carryover: `sceTtyWrite`'s interrupt-disable is
  now verified rather than a bare `di`, matching cache.c's inlined
  DIntr-shaped bracket), `glue.o` (landed 2026-08-21, fourth
  carryover: `VSyncSleepThread` is gone, `VSync2` moves in from a
  since-corrected `VSync2.c`, `sbrk` now queries `EndOfHeap()` under
  the same verified-disable bracket), `filestub.o` (landed
  2026-08-21, fifth carryover and the biggest single-member landing
  since eeloadfile.o: absorbs `eestub.o`'s entire device-dispatch role
  -- now retired -- into a flat 8-fn `sce*` family with no more device
  table, a 16-byte `Iob` down from 1.0's 36, and its own eeloadfile.o-
  shaped version handshake), `intr.o` (landed 2026-08-21, sixth,
  brand new: `EnableIntc`/`DisableIntc`/`EnableDmac`/`DisableDmac`/
  `SetAlarm`/`ReleaseAlarm` and their six i-variants move out of
  klib.o's raw syscall table into real DIntr/EIntr-bracketed
  wrappers), and `thread.o` (landed 2026-08-21, seventh, brand new:
  `InitThread` lazily creates a dedicated helper thread that
  `iWakeupThread`/`iRotateThreadReadyQueue` -- also moved out of
  klib.o -- defer real thread-context work to), and `iopreset.o`
  (landed 2026-08-21, eighth, brand new: `sceSifResetIop` is the real
  IOP reset primitive, a direct SIF-DMA "reset packet" transmission
  bypassing `sceSifSendCmd` entirely; `sceSifRebootIop`/`SyncIop`/
  `IsAliveIop` are thin wrappers/bit-tests over it and the same
  `SIF_SMFLG` register other members already poll), and `tlbfunc.o` +
  `tlbtrap.o` (landed 2026-08-21, ninth and tenth, the last two brand-
  new members other than the empty `iopinfo.o`: `tlbtrap.o` turned out
  to be genuine hand-written assembly, not C — SCE's own object's own
  FILE symbol reads "tlbtrap.s" — three privileged exception-vector
  bodies (`kTLBException`/`kExitTLBHandler`/`kDebugException`) sharing
  one register-save area, `kTLBException` escaping its restricted
  exception context via a self-`eret` redirect into a small
  relocatable stub, `xlaunch`, that calls the user's
  `kTLBRefillHandler` in ordinary function-call context; `tlbfunc.o`
  is the usual raw-syscall-table split (`PutTLBEntry`/`SetTLBEntry`/
  `GetTLBEntry`/`ProbeTLBEntry`/`ExpandScratchPad` + i-variants, all
  4-instruction stubs) over real privileged COP0 TLB-write bodies only
  reachable via a syscall-vector install table, plus `SetTLBHandler`/
  `SetDebugHandler`/`DumpTLB`.  Caught one genuine 990721 miscompile
  along the way, not just a cosmetic residual — see issues.txt #31),
  and `kprintf.o` (landed 2026-08-21, eleventh, the last carryover
  with an identical symbol set at both vintages — same 9 functions,
  no adds/drops.  Two real bugs fixed: `scePrintf` used to leak its
  `_putchar = deci2Putchar` override forever (never restored), forcing
  every `kprintf()` to defensively reset `_putchar = serialPutchar` on
  every call as a workaround; 2.0 fixes this at the root by having
  `scePrintf` save/restore `_putchar` around its own call, letting
  `kprintf()` drop the now-redundant reset.  Also the first member to
  expose a real 990721-vs-991111 codegen delta: 2.0's `kprintf.o`
  byte-matches freesce's own installed 991111 toolchain, not the
  990721 parity compiler used everywhere else in this tree — see
  "Milestone 1.5 kprintf.o RESULTS" below for why that's not
  surprising), and `sifcmd.o` (landed 2026-08-22, twelfth, the sixth
  carryover: no public function added or dropped, but a REAL init/exit
  guard replaces a dead 1.0 flag — 1.0's `sceSifInitCmd` had no
  idempotency check at all and would double-register its DMAC5 handler
  on a second call — plus a new SIF0 DMA channel pre-flight check
  (clear a stale D_STAT completion bit, call the already-existing
  `sceSifSetDChain()` if the channel's D5_CHCR "start" bit isn't set
  yet) confirmed bit-for-bit against ps2sdk's independent
  reimplementation of the same two checks. See "Milestone 1.5
  sifcmd.o RESULTS" below), and `sifrpc.o` (landed 2026-08-22,
  thirteenth, the seventh carryover and the biggest single landing
  since filestub.o: a real architectural shift, not a rebuild. `_data_
  table` grows from 9 to 11 words (matching ps2sdk's own struct
  exactly). Client-side waits move from thread-based (GetThreadId/
  SleepThread/iWakeupThread) to semaphore-based (CreateSema/DeleteSema/
  WaitSema/iSignalSema), confirmed via the object's own undefined-
  symbol list, while the server-dispatch side stays thread-based
  (confirmed unchanged in both the real object and ps2sdk's independent
  reimplementation). A new per-client response-packet table
  (`_free_buffer2`, SCE's own recovered name) lets a CALL response go
  straight to the slot matching the client's own request index instead
  of always cycling the shared ring, and closes a real unprotected race
  1.0 has in `sceSifExecRequest`. `sceSifInitRpc` gains a proper IOP-
  independent fast-reinit guard (`SIF_SYSREG_RPCINIT`), confirmed
  bit-for-bit against ps2sdk's own implementation of the same
  mechanism. Two brand-new public functions, `sceSifRemoveRpc`/
  `sceSifRemoveRpcQueue`. One real pre-existing bug found and fixed
  along the way (not a 2.0 change): `sceSifGetOtherData` was missing
  `other->pktaddr = other;` in the currently-shipped 1.0-vintage
  source, confirmed present in both reference objects. See "Milestone
  1.5 sifrpc.o RESULTS" below), and `klib.o` (landed 2026-08-22,
  fourteenth and LAST real member: 121/122 functions byte-exact
  against DTL-S12010, `.data` (16B, `__ps2_klibinfo__`) EXACT, by far
  the cleanest full-member landing in the milestone. 5 same-slot
  renames (Load->LoadExecPS2, Exec->ExecPS2, ForceRead->
  SetOsdConfigParam2, ForceWrite->GetOsdConfigParam2, SetHeap->
  ExecOSD), one demotion back to anonymous (ChangeThreadStack(63)->
  RFU063), 21 newly-named entries at former RFU placeholder slots
  (the OsdConfigParam/GsHParam/GsVParam family at 74-79,
  Enable/DisableIntcHandler/DmacHandler + i-variants at 92-95,
  SetPgifHandler at 114, iGsGetIMR), all cross-checked against
  ps2sdk's kernel.h for signature. One real bug found and fixed:
  `RemoveSbusIntcHandler` shared `AddSbusIntcHandler`'s syscall slot
  (10) in 1.0's still-shipped source -- confirmed from 1.0's own
  klib.o, a genuine SCE pre-release defect; 2.0 gives it slot 11. Six
  names that used to live in their own per-function files from
  freesce's initial import (pre-RE convenience splits, not Milestone
  1.5 decisions) are absorbed back in: `AddIntcHandler2`,
  `AddDmacHandler2`, `EndOfHeap`, `SetVSyncFlag`, `iGsPutIMR`,
  `isceSifDmaStat` (files deleted, in git history), plus
  `klibinfo20.c`'s `__ps2_klibinfo__` shim, now owned directly. See
  "Milestone 1.5 klib.o RESULTS" below and issues.txt #35).
  **This completes Milestone 1.5**: all 17 real 2.0 members plus the
  empty `iopinfo.o` placeholder are now landed.
  Detail: "STATUS TABLE — SDK 2.0 / Milestone 1.5" below.
- **What freesce ships today is Milestone 1.5 complete**: every
  member `libkernl.a`/`libkernl_sky.a` build from that has a 2.0
  counterpart is now that 2.0-vintage source, not a 1.0/2.0 mix
  anymore. `klib.o` (rebuilt in place 2026-08-22, now minus its old
  SyncDCache/iSyncDCache syscall slots, minus the 12 Intc/Dmac/Alarm
  names and 2 ThreadReadyQueue/Wakeup names intr.c/thread.c now
  supersede, *and* minus its old RFU107 slot, now `sceSifStopDma.c`)
  joins `eeloadfile.o` (replacing 1.0's `eeloadelf.o`; its
  link-completeness shim `klibinfo20.c` is gone too, absorbed into
  klib.c), `cache.o` (new at 2.0, no 1.0 file to replace), `filestub.o`
  (rebuilt in place, absorbing 1.0's `eestub.o` -- now retired --
  along the way), `intr.o`/`thread.o` (both new at 2.0, no 1.0 file to
  replace, each superseding a slice of klib.o's raw syscall table with
  real logic), `iopreset.o` (also new at 2.0, absorbing klib.o's
  `RFU107` slot as `sceSifStopDma.c`),
  `tlbfunc.o`/`tlbtrap.o` (both new at 2.0, no 1.0 file to replace —
  TLB entry manipulation and the TLB-refill/debug exception vectors),
  `iopheap.o`/`deci2.o`/`tty.o`/`glue.o`/`sifcmd.o`/`sifrpc.o` (all six
  rebuilt in place, same member name both vintages, `sifrpc.o` now also
  carrying its own `sceSifExitRpc`), and `kprintf.o` (also
  rebuilt in place, same member name both vintages, same 9-function
  symbol set). Only `padstub.o` has no 2.0 counterpart at all (2.0
  drops the pad-backend stub with no replacement identified yet) and
  so stays 1.0-vintage; see the mix column in the 2.0 status table.
- **Milestone 2 (2.4 diff-forward) is MEMBER-COMPLETE as of
  2026-08-26**: all 22 members of the real 2.4 libkernl.a have their
  2.4-shape sources landed.  8 fully byte-exact (deci2, initsys,
  tlbfunc, tlbtrap, alarm, libosd, exit, iopinfo), klib.o at 123/126
  with every 2.4 rename in, the rest structural at documented landing
  quality -- see "Progress, 2026-08-26 (continued): MILESTONE 2
  MEMBER-COMPLETE" below for the full tally, the parity-compiler
  resolution (991111 is the 2.4-era builder), and the new
  source-shape idioms.  The paragraph below is the earlier
  in-progress record, kept for history.  `alarm.o`/
  `libosd.o` landed 2026-08-24 (89eb25e on `sdk-2.4`), both zero-diff
  3.0.3-identical carryovers. `klib.o` got its first real 2.4 work
  2026-08-25 (66acf51): SetAlarm/ReleaseAlarm/iSetAlarm/iReleaseAlarm
  move back into klib.o as plain raw slots at new syscall numbers
  (252/253/-254/-255), `_InitTLB` (130) added as a new raw slot, and
  the `__ps2_klibinfo__` version blob corrected to "PsIIlibkernl2540"
  (not "...2000"). klib.o is NOT fully 2.4-landed yet -- see "Progress,
  2026-08-25: klib.o's first real 2.4 work" below for what's still
  open and why. `thread.o` landed the same day (a690dd5): topArg's
  single-slot defer command becomes a 512-entry ring buffer, and gains
  a brand new third producer, `iSuspendThread` -- see "Progress,
  2026-08-25: thread.o's ring-buffered defer queue" below. `intr.o`
  landed the same day too (dc20fb7): new `QueryIntrContext`, and
  EnableIntc/DisableIntc/EnableDmac/DisableDmac's inlined di/sync.p
  spin-loop replaced by calls to the already-existing DIntr()/EIntr()
  -- see "Progress, 2026-08-25: intr.o's QueryIntrContext + DIntr/EIntr
  factor-out" below, including a real methodology finding (the real
  2.4 compiler beats the 990721 parity one for this new-at-2.4
  content). `cache.o` landed the same day too (4a32a83): same
  DIntr/EIntr factor-out pattern applied to SyncDCache/InvalidDCache --
  see "Progress, 2026-08-25: cache.o's DIntr/EIntr factor-out" below,
  including a `memberdiff.py` tooling-gap finding (a branch-target
  masking miss, not a real content bug -- worth knowing about for the
  rest of Milestone 2, several more members likely hit the same static
  intra-file `jal` pattern). See "Work order" below for the rest of the
  milestone.

## Version decision: 1.0 FIRST, then diff forward

Target = SDK 1.0's libkernl.a (DTL-S12000, libs dated Sep 3 1999,
/u/aap/lib/ps2/DTL-S12000/sce/ee/lib/libkernl.a; extracted to
/u/aap/fun/toolps2/libdev-ref/kernl10/).  12 members, the ROOT of the
lineage: 2.0 (17 members) is Milestone 1.5, 2.4 (22 members) the first
big diff-forward milestone, 3.0.3 (30 members) the delta pass after
that.  10 of 2.4's members are byte-identical to 3.0.3's, so the
forward pass reuses work heavily.

CAVEAT (from uyjulian via aap, 2026-08-21): **1.0 is a PRE-RELEASE** —
the first proper release was 1.3.4, which has not leaked.  1.0 remains
the earliest available binary anchor (the root of the lineage) so the
strategy is unchanged, but its unfinished edges (fs_*-only filestub,
sce* stubs in eestub.o, the one-fd driver-table bug, no separate
thread/intr/cache members) are pre-release artifacts, not a design
language the later milestones inherit.  The v1.10 crt0 (Oct 1999) and
2.0's wholesale rebuild (0/9 carryovers byte-identical) bracket the
1.3.x gap: 2.0 is the first RELEASE-grade libkernl we have.

## Toolchain (SOLVED 2026-08-16)

The 1.0 builder is 2.9-ee-990721 — /u/aap/lib/ps2/EB-S8220/sce/ee/gcc
(Linux i386; runs NATIVELY after glibc-32bit install on void).
PROOF: the serialPutchar probe compiled with it is BYTE-IDENTICAL to
1.0 kprintf.o's (0 differing instruction lines, incl. the frame-ful
sibling call).  e_flags: 990721's default output = 0x20924001, same
as the 1.0 refs; all 1.0 members are -G0 (no .sdata/.sbss).
Our 2.9-ee-991111 is a near-twin: structurally identical codegen but
NO frame-ful sibcall (990721 does; 991111's calls.c gate refuses) —
a documented delta for the ee-gcc track, and the reason to build
against 990721 for byte parity.

## Decomposition decision

One TU per member, exactly SCE's layout (klib.c, glue.c, deci2.c,
tty.c, kprintf.c, sifcmd.c, sifrpc.c, eestub.c, filestub.c, padstub.c,
eeloadelf.c, iopheap.c).  The current one-function-per-file split is
absorbed into the member sources as they land.  The TOOL-vintage
filestub/kprintf stay in the diag track (/u/aap/fun/toolps2/build/
libkernl-tool/) and are NOT part of this library (their vintage is
post-1.0; the 1.0 members are the roots to reverse).

## Method per member

1. Build against 990721 with the parity flags (-O2 -G0 -mno-abicalls,
   e_flags 0x20924001; scheduling flags per member).
2. scripts/memberdiff.py harness (Phase 0): build member, extract ref,
   per-function normalized diff, score per function + per member.
3. Chase deltas: asm/data/symbol classes byte-exact; C byte-exact via
   source-shape work (the serialPutchar/kputchar probes show the scale:
   0-diff and 7-line register-shape deltas from the same compiler).
4. Archive check: member names, order, per-member U-sets.

## Warning policy

The SCE (2.9) parity build intentionally emits 20 warnings, all
"initialization from incompatible pointer type" in eestub.c's dev table
(casting the fn pointers would change the .data relocation form -- see
the Makefile comment by the per-object rule).  Everything else must
stay at ZERO warnings; the zero-warnings check is on the build log
minus eestub.c.

## STATUS TABLE — SDK 1.0 (12 members, DONE, all -G0, flags 0x20924001)

| member      | size  | symbols (1.0)                          | status |
|-------------|-------|-----------------------------------------|--------|
| klib.o      | 24235 | 130 T — turns out to be a PURE SYSCALL TABLE: all 130 entries are the identical 4-instruction `li $v1,N; syscall; jr $ra; nop`, nothing else (1.0 has NO separate thread.o/intr.o/cache.o/diei.o; no DIntr/EIntr/_iWakeupThread/InitThread yet -- confirmed by their absence from the 130-symbol table, not inferred) | LANDED 2026-08-21 — 127/130 byte-exact incl. .data (37B, a two-C-string version blob, "versionID:0.30:k0.6.0\0PsIIlibkernl100"); 3 residuals are compiler width-safety code for `short`/`uint16_t` params eekernel.h already declares (SetGsCrt, SetAlarm, iSetAlarm), not bugs. **Integrated into KERNLFUNCS/the shipped build.** 42 of its 130 names collided with existing per-function files: 29 were byte-identical 1.0 syscalls and were absorbed (files deleted, in git history); 13 had genuinely different, later-SDK behaviour (EnableIntc/DisableIntc/EnableDmac/DisableDmac wrap DIntr/EIntr, 1.0 doesn't; SyncDCache/iFlushCache/iSyncDCache/iWakeupThread do real work beyond a syscall; FlushCache's file used syscall 43 where 1.0's slot is 100) and moved to `ee/src/lib/kernl/2.4-forward/` -- not built, not in VPATH, reference material for the Milestone 2 diff-forward pass. Both `libkernl.a` and `libkernl_sky.a` build clean and fully self-resolved (no new undefined symbols beyond the pre-existing newlib/SIF-RPC/kprintf set). See issues.txt #18. |
| glue.o      | 5068  | VSync VSyncSleepThread get_mem_info putnum close fstat getpid ioctl isatty kill lseek open read sbrk stat unlink write | LANDED 2026-08-21 — 17/17 byte-exact, .data exact, no .bss/.rodata (matches ref). Second 100% member after deci2.o. Absorbed 13 2.4-era per-function files (close/fstat/getpid/ioctl/isatty/kill/lseek/open/sbrk/stat/unlink/ttyglue/VSync -- all git-rm'd) into one glue.c; VSync2/SetVSyncFlag are a later addition and stay in VSync2.c, untouched. See issues.txt #17. |
| deci2.o     | 3212  | kputs + 10 sceDeci2* (NO GrpOpen/GrpClose yet) | LANDED 2026-08-21 — 10/10 byte-exact, no .data/.bss/.rodata (ref has none either). Dropped GrpOpen/GrpClose (2.4+ addition, not in 1.0) and a wrong "4th word work-area" theory: sceDeci2Open's args[3] is never written in 1.0 -- it passes stack garbage to Deci2Call, no work-area allocation exists in the object at all. See issues.txt #16. |
| tty.o       | 4600  | sceTtyInit sceTtyRead sceTtyWrite | RE-DIFFED 2026-08-21 — 3/7 byte-exact (QueueInit, QueuePeekWriteDone, QueuePeekReadDone); .rodata/.bss byte-exact. sceTtyHandler/sceTtyWrite/sceTtyRead/sceTtyInit structural (register alloc + scheduling). Two real bugs found+fixed: `socket` field needed `volatile` (dead-store-forwarding was eliding a reload the ref has); sceTtyWrite called 2.4-era DIntr()/EIntr() where 1.0 has raw unconditional `di`/`ei` (no diei.o yet, matches eestub.c's idiom). See issues.txt #15. |
| kprintf.o   | 7636  | _printf 1368 kprintf 88 scePrintf 88 printfloat 416 ftoi 148 itof 184 deci2Putchar 176 kputchar 44 serialPutchar 52 | LANDED 2026-08-21 — fresh 1.0 reconstruction, started from the diag-track TOOL-vintage probe (gstext.elf 2002-2006) and corrected forward. kputchar/deci2Putchar/serialPutchar/ftoi/kprintf/scePrintf all at the reference's exact instruction count (kprintf and scePrintf are structurally identical except which function goes into `_putchar`, no save/restore); .data (8B) and .bss (128B) byte-exact. printfloat (86/104 ins) and _printf (360/342 ins) carry real but understood residuals: gcc 2.9 reloads printfloat's `1e6` .rodata constant once per branch even though there is only one `dpmul(x,1e6)` call site (traced via relocations), plus one dead 8-byte zero-double pool entry we don't reproduce (.rodata 340B vs ref 356B); _printf needs one extra saved register because gcc 2.9's allocator doesn't coalesce the o/x/d/u cases' value+pointer pair onto the same two registers 1.0's does. itof (48/46 ins) is confirmed dead code (zero call sites in the real binary; the TOOL file's own original comment already said so) and deprioritized. Three real bugs found and fixed in the TOOL-vintage source along the way, independent of any vintage question: (1) `_printf`'s inner switch compared a 0..72 delta (`c = *p - '0'`) against raw-character-literal case labels that could never match — every specifier fell through to the literal-char default; (2) the `dp*` soft-double helpers were typed `uint64_t` and called with genuine double literals (`dpmul(x,1e6)`, `dpcmp(x,0.1)`), a silent truncating value-conversion instead of a bit-reinterpretation — confirmed by isolated host tests showing `uint64_t`-typed literals never pool to `.rodata` under this compiler while genuine `double` literals reproduce 1.0's exact pooling pattern; (3) `pad`/`mod` were declared once at function scope instead of being reset per `%`-conversion, so a satisfied width/length modifier would leak into the next conversion. See issues.txt #21. |
| sifcmd.o    | 7384  | SIF command layer (1.0 shape)          | LANDED 2026-08-21 — 8/16 functions byte-exact plus .data (4B) and .bss (616B) exact, confirming the full internal `_data_table` struct layout. The other 8 are structural matches with residuals of the same accepted class as elsewhere in this tree (register/scheduling choice, ratio 0.58-0.97), except `_sceSifCmdIntrHdlr` (ref 70 / ours 60 ins, ratio 0.28) whose gap is fully understood: a redundant bitfield mask GCC emits in the reference but not here, a `slt`/`movn` dead-code quirk that always resolves to the simpler `(size+15)>>4` we write directly, and a branch-likely scheduling choice GCC makes differently depending on delay-slot filler availability. Cross-checked struct layout and algorithm shape against ps2sdk's independently-written `ee/kernel/src/sifcmd.c`, which resolved a real mystery: `_data_table`'s offset-8 word (previously guessed "busy") is `iopbuf`, the IOP-side receive address `_change_addr`'s handler patches. **Integrated into KERNLFUNCS/the shipped build.** See issues.txt #19. |
| sifrpc.o    | 8480  | SIF RPC layer (1.0 shape)              | LANDED 2026-08-21 — 5/18 functions byte-exact, plus .data (4B) and .bss (4132B) exact. The other 13 land at the reference's *exact* instruction count with only register-allocation/scheduling residuals -- no structural gaps left. Cross-checked against ps2sdk's independently-written ee/kernel/src/sifrpc.c for the algorithm shape, confirmed 1.0 predates its client_table addition (_data_table is a 9-word struct, not ps2sdk's 11; the "extra" two words are still there as unused1/unused2 padding, matching ps2sdk's own naming for its equivalent field) and confirmed 1.0's synchronization is thread-based (GetThreadId/SleepThread/iWakeupThread), not semaphore-based -- sifrpc.o's relocations never reference CreateSema/WaitSema/iSignalSema at all. freesce's own sifrpc.h, written before this reconstruction, already anticipated the thread-based design correctly (`tid` field where a later SDK has `sema_id`). **Integrated into KERNLFUNCS/the shipped build.** See issues.txt #20. |
| eestub.o    | 6600  | sceOpen sceClose sceRead sceWrite sceLseek sceIoctl over the dev table ("sim"=fs_*, "pads"/"pad"=pad_*, ""=nodev); 80B Dev slots, 16x36B IOB table, get_iob/new_iob/get_dev + _nodev/_nulldev helpers | LANDED 2026-08-16 — 9/11 functions byte-exact (incl. new_iob, get_iob, sceClose/Read/Write/Lseek/Ioctl); get_dev = structural (register-choice delta); sceOpen = 0.93 (sched2 store-order delta in the dispatch block). .data/.rodata/.bss/.rel.data byte-exact. |
| filestub.o  | 5148  | fs_init fs_open fs_close fs_read fs_write fs_lseek fs_ioctl + fs_open_intr/fs_read_intr (the DRFP reply copiers) -- the "sim" backend: host file server 0x80000001, per-op fnos 1-5 from the dev slots, async bit = (flag>>15)&1, fs_ioctl cmd 1 polls CheckStatRpc | LANDED 2026-08-16 -- 1/9 byte-exact (fs_ioctl); the rest structural (62/62, 40/40, 32/32 ins counts all match). bss EXACT as of the 2026-08-16 review round (cd@0, rdata@0x40, _open_data@0x80, _close_data@0x190, _lseek_data@0x1a0, _read_intr_data@0x1c0, _read_data@0x1f0, _write_data@0x210, size 36B -- was mis-declared 24B, see notes/REVIEW-kernl10-2026-08-16.md; the "1.0 buffer overflow" framing in VERIFY-kernl10 trap #5 was wrong, there is no overflow in the reference). Residual classes (documented, shared with the other members): register allocation, the sll-24 byte-compare, srl-vs-dsrl on the mode extract, the delay nops. |
| padstub.o   | 2972  | pad_init pad_open pad_close pad_read pad_ioctl -- the "pads"/"pad" backend over the SIF pad server (0x80000002): bind+spin init, RPC open/close (fnos from dev+0x1c/0x24), 24B uncached pad-state copy, ioctl cmd 1 = uncached addr | LANDED 2026-08-16 -- 4/5 byte-exact (pad_open/close/read/ioctl); pad_init = 0.83 (the delay-spin's loop rotation: the ref carries two nops -- label/loop alignment -- and hoists the first decrement; semantics identical). bss/.rodata exact incl. "bind errr\n" as of the 2026-08-16 review round (_open_data was declared u_int[10]/40B, ref is 8B; fixed to [2]). |
| eeloadelf.o | 2148  | sceSifLoadElf ONLY (2.4's eeloadfile.o = 12 fns) | LANDED 2026-08-16 -- 0/1 exact: the single function is structural (86 vs 87 ins, 0.73 -- register allocation + the ref's sll-24 byte-compare idiom vs our beqz); the bind/spin/copy/RPC flow all verified. .data/.bss/.rodata exact (_le_bind=-1, _le_data 264B, cd@0x108); re-confirmed by the 2026-08-16 review round (only member of the five with no bss-size issue, alongside eestub.o). |
| iopheap.o   | 3488  | sceSifAllocIopHeap sceSifFreeIopHeap sceSifInitIopHeap sceSifLoadIopHeap (2.4's has 11) | LANDED 2026-08-16 -- 2/4 byte-exact (Alloc/Free); Init 0.96; Load 0.53 (the copy loop + the frame/allocation; the do-while spelling is the right shape). bss/data/rodata exact as of the 2026-08-16 review round: cd@0, rdata@0x40 (aligned 64), _aih_data@0x80 (aligned 64), _fih_data@0x90, _lih_data@0xa0, size 260B (was mis-declared 264B); "iop heapinit\n"/"bind errr\n"/"iop heap init exit \n"/"name %s nsize %d\n". |

## STATUS TABLE — SDK 2.0 / Milestone 1.5 (17 members, flags 0x20924001)

Reference: DTL-S12010 (Aug 2000 disc), `ar t .../libkernl.a`.  "role"
is relative to the 1.0 archive; "shipped as" is what freesce's own
`libkernl.a`/`libkernl_sky.a` actually links today for that slot,
since freesce ships a deliberate 1.0/2.0 mix (see "Current state"
above) rather than requiring the whole milestone to land at once.
Full per-member diff/rationale in "Milestone 1.5 findings" below.

| member      | role                              | status         | shipped as |
|-------------|------------------------------------|----------------|------------|
| eeloadfile.o | renamed+grown from eeloadelf.o (1->7 fns) | **LANDED 2026-08-21** — see "Milestone 1.5 eeloadfile.o RESULTS" below | 2.0 |
| cache.o     | NEW — InvalidDCache/SyncDCache + i-variants | **LANDED 2026-08-21** — see "Milestone 1.5 cache.o RESULTS" below | 2.0 |
| klib.o      | carryover, 0/9 byte-identical to 1.0's shape (real diff is much bigger than the intr.o/thread.o/iopreset.o splits alone: 2.0 also adds AddDmacHandler2/AddIntcHandler2/Enable-DisableDmacHandler/EnableIntcHandler/EndOfHeap/ExecOSD/ExecPS2/GetGsHParam/GetGsVParam/GetOsdConfigParam(2)/LoadExecPS2/SetGsHParam/SetGsVParam/SetOsdConfigParam(2)/SetPgifHandler/SetVSyncFlag/iGsGetIMR/iGsPutIMR/isceSifDmaStat and drops ChangeThreadStack/Exec/ForceRead/ForceWrite/Load/SetHeap -- full diff confirmed via `ee-nm` against both real objects) | **LANDED 2026-08-22** — 121/122 functions byte-exact, `.data` EXACT (16B), see "Milestone 1.5 klib.o RESULTS" below | 2.0 (122 of 137 real 2.0 names now shipped from klib.c; the other 15 -- the 14 intr.o/thread.o underscore-prefixed raw slots plus sceSifStopDma -- ship from their own tiny members, a deliberate Milestone 1.5 split; SyncDCache/iSyncDCache have no raw slot left in the real 2.0 object at all, cache.o's real logic fully supersedes them) |
| glue.o      | carryover, 0/9 byte-identical      | **LANDED 2026-08-21** — 13/17 byte-exact, see "Milestone 1.5 glue.o RESULTS" below | 2.0 |
| deci2.o     | carryover, 0/9 byte-identical      | **LANDED 2026-08-21** — 10/10 byte-exact, see "Milestone 1.5 deci2.o RESULTS" below | 2.0 |
| tty.o       | carryover, 0/9 byte-identical      | **LANDED 2026-08-21** — 3/7 byte-exact, see "Milestone 1.5 tty.o RESULTS" below | 2.0 |
| kprintf.o   | carryover, 0/9 byte-identical      | **LANDED 2026-08-21** — 0/9 byte-exact but kprintf/scePrintf hit exact instruction counts, see "Milestone 1.5 kprintf.o RESULTS" below | 2.0 |
| sifcmd.o    | carryover, no public fn added/dropped, real init/exit guard + SIF0 DMA pre-flight added | **LANDED 2026-08-22** — 7/16 byte-exact, see "Milestone 1.5 sifcmd.o RESULTS" below | 2.0 |
| sifrpc.o    | carryover, grows to 11-word _data_table, thread->semaphore client waits, +2 new public fns | **LANDED 2026-08-22** — 3/22 byte-exact, see "Milestone 1.5 sifrpc.o RESULTS" below | 2.0 |
| filestub.o  | carryover, grows to 8-fn `sce*` family (absorbs eestub's stubs as real implementations) | **LANDED 2026-08-21** — 3/12 byte-exact, see "Milestone 1.5 filestub.o RESULTS" below | 2.0 |
| iopheap.o   | carryover, 0/9 byte-identical      | **LANDED 2026-08-21** — see "Milestone 1.5 iopheap.o RESULTS" below | 2.0 |
| intr.o      | NEW — Enable/DisableIntc/Dmac + i-variants + Set/ReleaseAlarm + i-variants, pulled out of klib.o's syscall table | **LANDED 2026-08-21** — 6/12 byte-exact (all six i-variants), see "Milestone 1.5 intr.o + thread.o RESULTS" below | 2.0 |
| thread.o    | NEW — InitThread, iWakeupThread, iRotateThreadReadyQueue | **LANDED 2026-08-21** — 2/4 byte-exact, see "Milestone 1.5 intr.o + thread.o RESULTS" below | 2.0 |
| tlbfunc.o   | NEW — TLB entry manipulation + ExpandScratchPad + SetDebugHandler | **LANDED 2026-08-21** — 11/19 byte-exact, see "Milestone 1.5 tlbfunc.o + tlbtrap.o RESULTS" below | 2.0 |
| tlbtrap.o   | NEW — kDebugException/kExitTLBHandler/kTLBException/xlaunch (TLB exception vectors) | **LANDED 2026-08-21** — 3/3 byte-exact, see "Milestone 1.5 tlbfunc.o + tlbtrap.o RESULTS" below | 2.0 |
| iopreset.o  | NEW — rewrite (not rename) of eestub's IOP-facing half: sceSifRebootIop/ResetIop/SyncIop/IsAliveIop | **LANDED 2026-08-21** — 2/4 byte-exact, see "Milestone 1.5 iopreset.o RESULTS" below | 2.0 |
| iopinfo.o   | NEW but genuinely EMPTY compilation unit (0-byte .text/.data/.bss, archive placeholder) | **not needed** — nothing to reconstruct | n/a |
| eestub.o    | GONE at 2.0 (sim-backend stub folded into filestub's grown `sce*` family) | n/a — retired concept, not a task | **retired 2026-08-21** (`git rm`, recoverable from history) now that filestub.o's own `sce*` family covers everything it provided |
| padstub.o   | GONE at 2.0 (pad-backend stub, no replacement identified yet) | n/a — retired concept, not a task | 1.0 (still shipped) |

## Work order

Phase 0  memberdiff.py harness (build/score loop vs kernl10/) — DONE;
         record per-member 1.0-vs-2.4 function diffs (forward-pass map).
Phase 1  DONE. stub/syscall class: klib.o's raw syscalls, eestub.o,
         padstub.o.  All three LANDED and integrated (see table).
Phase 2  DONE. small C: eeloadelf.o, iopheap.o, deci2.o, glue.o = LANDED
         (see table). tty.o re-diffed 2026-08-21 (see table, issues.txt
         #15; not 100% but re-diffed and improved, same as eestub.o's
         acceptance bar). deci2.o and glue.o are both 100% byte-exact.
Phase 3  filestub.o (fs_* core) = LANDED (see table). kprintf.o needed a
         fresh 1.0 reconstruction (not a retarget) — DONE, see table.
Phase 4  DONE. sifcmd.o, sifrpc.o and kprintf.o (the big C members) =
         LANDED (see table). All 12 members of the 1.0 milestone are now
         LANDED and integrated into KERNLFUNCS/the shipped build.
Then     Milestone 1.5: 2.0 diff-forward (DTL-S12010, Aug 2000 disc,
         17 members; 9 carryover members + cache/intr/thread/tlbfunc/
         tlbtrap/iopreset/iopinfo/eeloadfile).  ALL 9 carryovers were
         rebuilt at 2.0 (0/9 byte-identical), so this is a real
         reconstruction milestone, not a rename pass.  filestub becomes
         the 8-fn sce* family; eestub/padstub gone.  TRIGGERED 2026-08-21:
         librw needs sceSifLoadModule, which doesn't exist at all in 1.0
         (eeloadelf.o is sceSifLoadElf only) -- 2.0 is also the first
         line actual shipped games used (1.0/TOOL are pre-launch dev
         kits), making it a more useful target than the previously
         planned 2.4 diff-forward.  Minimal first step (not the full
         17-member milestone): reconstruct eeloadfile.o alone, replacing
         eeloadelf.c -- see "Milestone 1.5 findings" below for the full
         member diff and the eeloadfile.o disassembly.  DONE 2026-08-21,
         see "Milestone 1.5 eeloadfile.o RESULTS" below.  Picked off a
         second member the same session: cache.o (real SyncDCache/
         InvalidDCache + i-variants, superseding klib.c's two 1.0
         syscall-slot stand-ins of the same names) -- DONE 2026-08-21,
         see "Milestone 1.5 cache.o RESULTS" below.  First *carryover*
         member rebuilt the same session too: iopheap.o (same name at
         both vintages, but 0/9 byte-identical to 1.0's shape -- a real
         rebuild, not a recompile) -- DONE 2026-08-21, see "Milestone
         1.5 iopheap.o RESULTS" below.  Second carryover the same
         session: deci2.o -- 9 of 10 functions 0/9 byte-identical to
         1.0, only sceDeci2Open changed (gained a real work-area
         pointer) -- DONE 2026-08-21, 10/10 byte-exact, see "Milestone
         1.5 deci2.o RESULTS" below.  Third carryover the same
         session: tty.o -- 3 of 7 functions (QueueInit/
         QueuePeekWriteDone/QueuePeekReadDone) byte-identical to 1.0;
         the real change is sceTtyWrite's interrupt disable, now
         verified (`di; sync.p; retry until Status.EIE clears`) rather
         than 1.0's bare unconditional `di` -- DONE 2026-08-21, 3/7
         byte-exact (same count as 1.0's own landing), see "Milestone
         1.5 tty.o RESULTS" below.  Fourth carryover the same session:
         glue.o -- VSyncSleepThread and its .data flag are gone,
         VSync is back to a plain busy-poll, VSync2 moves in from a
         since-corrected VSync2.c (the old draft is confirmed WRONG
         for 2.0, relocated to 2.4-forward/), and sbrk queries
         EndOfHeap() under the same verified-disable bracket cache.c/
         tty.c already use -- DONE 2026-08-21, 13/17 byte-exact, see
         "Milestone 1.5 glue.o RESULTS" below.  Fifth carryover the
         same session, and the biggest single-member landing since
         eeloadfile.o: filestub.o -- absorbs eestub.o's entire
         device-dispatch role (now retired, `git rm`'d) into a flat
         8-fn sce* family, no more device table, a 16-byte Iob down
         from 1.0's 36, and its own eeloadfile.o-shaped version
         handshake -- DONE 2026-08-21, 3/12 byte-exact, see "Milestone
         1.5 filestub.o RESULTS" below.  Sixth and seventh members the
         same session: intr.o and thread.o, both brand new at 2.0 (no
         1.0 equivalent) and both peeling names off klib.o's raw
         syscall table the same way cache.o did for SyncDCache/
         iSyncDCache -- intr.o takes Enable/DisableIntc/Dmac + Set/
         ReleaseAlarm and their six i-variants (DIntr/EIntr-bracketed
         real wrappers around the renamed raw slots); thread.o takes
         iRotateThreadReadyQueue/iWakeupThread (deferred to a lazily-
         created helper thread) and adds InitThread, a genuinely new
         public entry point -- DONE 2026-08-21, 6/12 and 2/4 byte-exact
         respectively, see "Milestone 1.5 intr.o + thread.o RESULTS"
         below.  Eighth member, same session: iopreset.o -- brand new
         at 2.0 like intr.o/thread.o, and the smallest of the three
         still-unstarted new members (tlbfunc.o/tlbtrap.o/iopreset.o)
         at pick time.  sceSifResetIop is the real primitive (a direct
         SIF-DMA "reset packet" transmission, bypassing sceSifSendCmd
         entirely); sceSifRebootIop/SyncIop/IsAliveIop are thin
         wrappers/bit-tests over it and SIF_SMFLG.  Also absorbed
         klib.o's RFU107 slot as sceSifStopDma.c (a 15th name peeled
         off klib.o's raw syscall table, on top of intr.o/thread.o's
         14) and added one new function, sceSifExitRpc, directly into
         the still-1.0-vintage sifrpc.c (needed for sceSifRebootIop,
         and the only clean way to reach sifrpc.c's own file-static
         _sceSifInitCheck flag) -- DONE 2026-08-21, 2/4 byte-exact,
         see "Milestone 1.5 iopreset.o RESULTS" below.  Ninth and
         tenth members, same session: tlbfunc.o and tlbtrap.o -- the
         last two brand-new (no 1.0 equivalent) members besides the
         empty iopinfo.o placeholder.  tlbtrap.o turned out to be
         genuine hand-written assembly (confirmed from its own FILE
         symbol, "tlbtrap.s", before writing anything): three
         privileged exception-vector bodies sharing one register-save
         area, kTLBException escaping its restricted exception context
         via a self-eret redirect into a small relocatable stub
         (xlaunch) that calls the installed kTLBRefillHandler in
         ordinary call context.  tlbfunc.o is the usual raw-syscall-
         table split over real privileged COP0 TLB-write bodies, plus
         SetTLBHandler/SetDebugHandler/DumpTLB/InitTLBFunctions --
         DONE 2026-08-21, 3/3 and 11/19 byte-exact respectively (both
         .data/.rodata/.bss sections EXACT), catching one genuine
         990721 miscompile (not just a cosmetic residual) along the
         way -- see "Milestone 1.5 tlbfunc.o + tlbtrap.o RESULTS" below
         and issues.txt #31.  Eleventh member, same session (later,
         same day): kprintf.o -- the only carryover with an identical
         symbol set at both vintages (no adds/drops, just per-function
         codegen deltas), and the first member to expose a genuine
         990721-vs-991111 toolchain delta: 2.0's kprintf.o byte-matches
         freesce's own installed 991111, not the 990721 parity
         compiler every other member in this tree matches.  Two real
         bugs fixed (scePrintf's leaked _putchar override, kprintf's
         now-redundant defensive reset) -- DONE 2026-08-21, 0/9
         byte-exact but kprintf/scePrintf hit exact instruction counts
         under 991111, see "Milestone 1.5 kprintf.o RESULTS" below and
         issues.txt #32.  Twelfth member, next session (2026-08-22):
         sifcmd.o -- the sixth carryover, picked for having no public
         function added or dropped (confirmed via the preliminary
         ee-nm scoping pass), just two new file-statics and a rename.
         The real content: a genuine init/exit guard (_cmd_init_check)
         where 1.0 had a dead flag and no idempotency check at all (a
         real latent double-init bug 2.0 closes), and a new SIF0 DMA
         channel pre-flight step (clear a stale D_STAT completion bit,
         conditionally call the already-existing sceSifSetDChain())
         confirmed bit-for-bit against ps2sdk's independent
         reimplementation of the same two register checks -- DONE
         2026-08-22, 7/16 byte-exact, see "Milestone 1.5 sifcmd.o
         RESULTS" below and issues.txt #33.  Thirteenth member, same
         session: sifrpc.o -- the seventh carryover and the biggest
         landing since filestub.o, a real architectural shift: _data_
         table grows 9->11 words, client-side waits move thread->
         semaphore-based (server dispatch stays thread-based,
         confirmed against ps2sdk too), a new per-client response-
         packet table (_free_buffer2) closes a real unprotected race
         in sceSifExecRequest, sceSifInitRpc gains a proper IOP-
         independent fast-reinit guard (SIF_SYSREG_RPCINIT, confirmed
         bit-for-bit against ps2sdk), and two brand-new public
         functions (sceSifRemoveRpc/RemoveRpcQueue) land alongside a
         real pre-existing sceSifGetOtherData bug fix (a missing
         `other->pktaddr = other;`, confirmed present in both
         reference objects but absent from the shipped 1.0-vintage
         source) -- DONE 2026-08-22, 3/22 byte-exact, see "Milestone
         1.5 sifrpc.o RESULTS" below and issues.txt #34.  Fourteenth
         and last real member, same day (2026-08-22): klib.o -- the
         eighth carryover, and by far the cleanest full-member landing
         of the milestone: 121/122 functions byte-exact, `.data` EXACT.
         5 same-slot renames, one demotion back to an anonymous RFU
         slot, 21 newly-named entries at former RFU placeholders (all
         signatures cross-checked against ps2sdk's kernel.h), one real
         bug fixed (`RemoveSbusIntcHandler` sharing `AddSbusIntcHandler`'s
         syscall slot in 1.0's still-shipped source), and six
         pre-RE convenience-split files absorbed back in -- DONE
         2026-08-22, see "Milestone 1.5 klib.o RESULTS" below and
         issues.txt #35.  Current per-member status for all 17 real
         2.0 members: "STATUS TABLE — SDK 2.0 / Milestone 1.5" above.
         **Milestone 1.5 is now COMPLETE**: all 17 real members plus
         the empty iopinfo.o placeholder are landed and integrated;
         `libkernl.a`/`libkernl_sky.a` build entirely from 2.0-vintage
         sources except `padstub.o` (no 2.0 counterpart exists at all).
Then     Milestone 2: 2.4 diff-forward (22 members; 10 already 3.0.3-
         identical).  Milestone 3: 3.0.3 delta (timer, timeralarm, erx,
         kprintf2, gp, converterr, iopnotify, thread additions).

## STATUS TABLE — SDK 2.4 / Milestone 2 (scoped 2026-08-24)

Scoped from the reference archives directly (`/usr/local/sce_24/ee/lib/libkernl.a`,
22 members, vs 2.0's 17 and 3.0.3's 30) as part of setting up the
`sdk-2.4` branch/worktree (`~/src/freesce_24`) -- no member work has
landed yet, this is scoping only. 5 members are new at 2.4 with no 2.0
counterpart: `alarm.o`, `diei.o`, `exit.o`, `initsys.o`, `libosd.o`.

Per-member, is 2.4's reference object byte-identical to 3.0.3's (so
whatever gets built for 2.4 also directly serves Milestone 3, no
rework)?

**CORRECTION (2026-08-24, session 2):** the "7 carry through unchanged"
claim below was wrong for 5 of the 7 -- it was based on the member
existing in both archives under the same name, not on an actual
extracted-object content diff. Doing that diff (2.0's real reference
from `/u/aap/lib/ps2/DTL-S12010` vs 2.4's from `/usr/local/sce_24`,
`.text`/`.data`/`.rodata`/`.bss` sizes and bytes, not archive-level
`cmp`) found only **2 of the 7 are genuinely free**:

- `iopinfo.o` -- still the empty placeholder, 0-byte `.text`/`.data`/
  `.bss` at both vintages, not built/archived at either (same "empty
  members contribute nothing" convention libcdvd's Makefile comment
  already documents). Zero work, confirmed.
- `tlbtrap.o` -- FULLY identical at both vintages: same `.text` size
  (0x35c), same relocation count (0x1c0 bytes), 0-byte `.data`/
  `.rodata`, same `.bss` size. Already in `KERNLFUNCS` unchanged.
  Zero work, confirmed.

The other 5 all have real, sometimes substantial, content differences
(sizes are `.text` 2.0->2.4, extracted-object): `cache.o` 620->636B,
`intr.o` 824->560B (2.4 is *smaller*, not just different), `iopheap.o`
608->1356B (more than double), `tlbfunc.o` 1352->1292B text but
`.data` 120->1612B (over 13x -- likely a real new table, not
register noise), and worst of all `eeloadfile.o` **6548->9600B with 6
new public functions** (`sceSifLoadStartModule(Buffer)`,
`sceSifStopModule`, `UnloadModule`, `SearchModuleBy{Name,Address}` --
this file's own **older** 2026-08-21 note, in the "Member diff, 1.0 ->
2.0" section below, already flagged this growth; the STATUS TABLE
below just didn't cross-reference it when scoped). These 5 move to the
diff-forward bucket, bringing it from 10 to 15 -- see the corrected
list below.

**Already-landed 2.0 members that carry through to 2.4 unchanged --
zero new work (2, corrected from 7 above):** `iopinfo.o`, `tlbtrap.o`.

**New-at-2.4 members whose content is already 3.0.3-identical too --
build once, serves both Milestone 2 and 3 (3, verified via
extracted-object `.text`/`.data`/`.rodata` diff, not just archive
presence):** `alarm.o` (5 fns: `setup`/`Copy`/`kCopy`/
`GetEntryAddress`/`InitAlarm`), `libosd.o` (6 fns: the same four
statics as `alarm.o` -- identical sizes, likely the same shared
boilerplate compiled per-object -- plus `PatchIsNeeded`/
`InitExecPS2`), `exit.o` (9 fns: `Copy`/`kCopy`/`setup`/`SetArg`/
`TerminateLibrary` statics, plus `ExecPS2`/`LoadExecPS2`/`Exit`/
`ExecOSD`). None have any 2.0 counterpart -- real from-scratch RE, just
only one target to hit instead of two.

**Already-landed 2.0 carryovers needing real diff-forward work (15,
corrected from 10 above):** `klib.o`, `glue.o`, `thread.o`, `deci2.o`,
`tty.o`, `kprintf.o`, `sifcmd.o`, `sifrpc.o`, `filestub.o`,
`iopreset.o`, plus `cache.o`, `intr.o`, `iopheap.o`, `tlbfunc.o`,
`eeloadfile.o` (moved up from the wrongly-scoped "free" list above) --
same treatment each already got for the 1.0-to-2.0 step, diffed one
step further forward against the 2.4 reference instead.
2026-08-25: `klib.o` PARTIALLY landed (66acf51, see "Progress,
2026-08-25: klib.o's first real 2.4 work" below -- alarm renumbering
and `_InitTLB` done, three renames still open, coupled to exit.o/
thread.o/glue.o). `thread.o` LANDED (a690dd5, see "Progress,
2026-08-25: thread.o's ring-buffered defer queue" below). `intr.o`
LANDED (dc20fb7, see "Progress, 2026-08-25: intr.o's QueryIntrContext
+ DIntr/EIntr factor-out" below): SetAlarm-family removal (from the
klib.o pass), new `QueryIntrContext`, and EnableIntc/DisableIntc/
EnableDmac/DisableDmac's inlined di/sync.p loop replaced by DIntr()/
EIntr() calls. `cache.o` LANDED (4a32a83, see "Progress, 2026-08-25:
cache.o's DIntr/EIntr factor-out" below): same DIntr/EIntr swap applied
to SyncDCache/InvalidDCache; also surfaced a `memberdiff.py` branch-
masking gap (documented, not fixed) that may recur on other members.
`tty.o` LANDED (1db8f93): 6/7 functions byte-identical to 2.0 outright
(zero work), only `sceTtyWrite` changed (same DIntr/EIntr swap,
unconditional both ways -- no `flag` gate at either vintage).
`deci2.o` confirmed a FREE WIN, no commit needed: its 2.0 and 2.4
reference objects are 100% byte-identical (`cmp` clean on the
extracted objects), so the already-landed 2.0 source is already
correct for 2.4 as-is. `iopreset.o` LANDED PARTIALLY (c6a5638):
sceSifResetIop gains one new `sceSifSetReg(SIF_SMFLG, 0x40000)` call
(clean, fully understood); sceSifRebootIop's `printf`->`scePrintf`
rename landed but its second copy loop has an unchased structural
gap; sceSifSyncIop NOT landed at first pass -- the real object calls a
brand new external symbol, `sceResetttyinit` (sic, triple "t",
confirmed from the object's own string table), with no reference
implementation anywhere in the tree at that point. `glue.o` LANDED
(12f9eb2), same session, and resolved that exact gap: new
`sceResetttyinit` (the symbol iopreset.o needed), VSync/VSync2 gain a
DIntr/EIntr bracket, sbrk's failure-path `ei` gains the `if(en)` gate
its success path already had (fixing SCE's own 2.0-era inconsistency),
putnum/get_mem_info gone. 13/16 exact. iopreset.c's sceSifSyncIop then
landed for real too (now calls sceResetttyinit, EXACT) -- iopreset.o
is now 2/4 exact, up from 1/4. See "Progress, 2026-08-25: glue.o's new
sceResetttyinit" below for the full writeup. `sifcmd.o` LANDED
(c62adf3): sceSifInitCmd's inlined di/sync.p loop and its
"already-initialized" branch's `ei` both become DIntr()/EIntr() calls
(with a duplicated inline epilogue + genuine EIntr tail call replacing
2.0's shared-epilogue jump); _sceSifCmdIntrHdlr's entry `ei` also
becomes EIntr() (its trailing `sync;ei` stays raw, unconverted, SCE's
own inconsistency). The other 14 functions are byte-identical to 2.0.
7/16 exact, matching the file's own 2.0 baseline exactly. `kprintf.o`
LANDED (0e760d9): `itof` (already dead code, zero callers, per its
1.0 landing note) is gone entirely; `_printf` gains a DIntr()/EIntr()
bracket around its whole body. Everything else in the file is
byte-identical to 2.0. 0/8 exact under the 991111 compiler this file's
own kernl-check uses -- matches the file's pre-existing baseline
(never had a fully byte-exact function even for unchanged carryovers).
`sifrpc.o` LANDED, mostly (4fe9e08): 10 of 22 functions changed. Most
are the same DIntr/EIntr swap (sceSifInitRpc, sceSifSetRpcQueue,
sceSifRegisterRpc, sceSifRemoveRpc, sceSifRemoveRpcQueue,
sceSifGetNextRequest, sceSifExecRequest's critical section). Two real
bug fixes found and landed: sceSifGetOtherData/sceSifBindRpc/
sceSifCallRpc now free the allocated packet (and delete the semaphore,
on one path) on every failure path after allocation succeeds -- 2.0
leaked both on every one of these error returns; and sceSifCallRpc's
write-back-before-send step does one combined
`sceSifWriteBackDCache(sendbuf, ssize<rsize?ssize:rsize)` call instead
of skipping the second call entirely when sendbuf==recvbuf. Most
changed functions land EXACT or within the already-documented
while-loop-rotation residual. Not landed: sceSifExecRequest's DMA-send
tail still has a real, not-yet-traced retry-looking gap. `filestub.o`
**COMPLETE as of 2026-08-26** (55dc9a2 .. fe19840, eight commits): by
far the largest member in this bucket, 12 -> 39 functions, all landed
with .data/.rodata/.bss byte-exact -- see "Progress, 2026-08-26:
filestub.o COMPLETE" below for the finale (including the parity-
compiler correction that affects OTHER members' accepted residuals
too), and the incremental "Progress, 2026-08-25" sections for the
history.
`.data` section fully EXACT (156B); the new semaphore layer
(_fs_iob_semid/_fs_fsq_semid/_fs_semid), the shared _sceCallCode RPC
dispatcher and the five thin wrappers it backs, new_iob/get_iob (_iob
grown 16->32), and sceFsInit's new interrupt-handler-registration +
double-buffer-handoff logic are all reversed and landed. Still open:
_sceFs_Rcv_Intr (900B)/_sceFs_Poff_Intr (44B) are empty placeholder
bodies only, scePowerOffHandler is unwritten, sceOpen/Close/Lseek/
Read/Write/Ioctl are still their unmigrated 2.0 bodies, and 15 more
brand-new functions (sceMkdir/sceFormat/sceAddDrv/sceDopen/sceDclose/
sceDread/sceGetstat/sceChstat/sceRename/sceSync/sceMount/sceLseek64/
sceDevctl/sceSymlink/sceReadlink/sceIoctl2) are entirely unwritten.
This is a multi-session member; treat it as its own standalone task
going forward rather than bundled with the other, much smaller,
diff-forward members in this bucket. **Continued same session
(79df6db, bf98f31, 9f661d8, f7d7fa3):** sceClose/sceLseek/sceOpen/
sceWrite/sceRead/sceIoctl all migrated too, plus `_sceFs_Rcv_Intr`'s
structure (1 of 5 completion shapes confirmed) -- **`.data` and `.bss`
are now both fully byte-exact**, completing all 12 of the original 2.0
functions' migration. See "Progress, 2026-08-25 (continued...)"
sections below for the full per-function writeup. A real SDK 2.4.2
disc was also found this session (`/u/aap/lib/ps2`, see
[[ps2-sdk-242-disc-found]]); filestub.o's 39 functions match it in
name and 34/39 in byte size against the `sce_24` reference this file
has been built against, so continuing against `sce_24` is safe except
for `scePowerOffHandler`/`_sceFs_Rcv_Intr` (both still open) --
`sceFsInit`/`sceRead`/`sceIoctl` were the other 3 flagged functions
and are now landed against `sce_24` without incident. `iopheap.o`
LANDED (9f95c54): real API growth, 4 functions -> 11. sceSifInitIopHeap/
sceSifAllocIopHeap byte-identical to 2.0, untouched. sceSifFreeIopHeap's
logic moves into new, more general sceSifFreeSysMemory (fno 2, same as
before); FreeIopHeap becomes a thin wrapper. New sceSifAllocSysMemory
(fno 4) sits alongside AllocIopHeap. Five new queries
(QueryMemSize/QueryMaxFreeMemSize/QueryTotalFreeMemSize/
QueryBlockTopAddress/QueryBlockSize, fnos 5-9) -- all already declared
in sifdev.h, unused until now; return 0 if never bound but 0xffffffff
(not 0) if the RPC call itself fails, a real deliberate distinction
from Alloc/Free's shape. The old separate `_aih_data`/`_fih_data`
arrays collapse into one shared `sdata` buffer (SCE's own recovered
name) reused by every <=3-word request. 7/11 exact, including ALL
new/changed content -- the 4 non-exact are untouched pre-existing
residuals.

**`eeloadfile.o` LANDED (3b2c143):** the largest single reconstruction
this session, 11 -> 18 functions -- already scoped in an earlier
session as "6 new public functions", turned out to be 7 plus a real
change to `_lf_version`. `_lf_version` gains a second wildcard
acceptable version tag ("....", a real `const char *` pointer variable
recovered from a real .data-size mismatch on the first attempt, not an
inline array). The addr/args/argp logic in `sceSifLoadModuleBuffer`
moves into new static `_sceSifLoadModuleBuffer` with a `result`
out-param; `_sceSifLoadModule` gains the same plus moves `fno` to 5th
position. Four brand-new entries (`sceSifStopModule` fno 7 -- SCE
duplicates the whole `_sceSifLoadModuleBuffer` body rather than
sharing it; `sceSifUnloadModule`/`sceSifSearchModuleByAddress` fnos
8/10; `sceSifSearchModuleByName` fno 9), all already declared in
sifdev.h. `.data`/`.rodata`/`.bss` all EXACT; every new/changed
function hits the reference's exact or near-exact instruction count.
Remaining residuals all trace to one root cause (tried and accepted
after two honest attempts): `_lf_version`'s second guard clause
compiles with the opposite fall-through arm from the reference, and
every caller inherits a correlated small gap downstream -- same
"shared-helper residual propagates to callers" pattern already
accepted for `_fs_sc1` elsewhere.

**`tlbfunc.o` re-scoped up, not attempted this session:** looked like a
small fix from its archive-level size delta (-60B, 19 functions both
vintages) but the function-name diff tells a different story -- 6
kernel-mode functions gone (`DumpTLB`, `kPutTLBEntry`, `kSetTLBEntry`,
`kGetTLBEntry`, `kProbeTLBEntry`, `kExpandScratchPad`) and 6 new ones
in their place (`Copy`, `kCopy`, `GetEntryAddress` -- the same
syscall-116 trampoline trio alarm.o/libosd.o already established --
plus a new raw `_SetTLBEntry`, and two genuinely new public entries,
`InitTLB`/`InitTLB32MB`). A real restructuring, not a quick diff --
same difficulty class as `graph018.o` on the other half of this
convergence effort (see `SDK24-PLAN.md`). Needs its own pass to trace
what `InitTLB`/`InitTLB32MB` actually do before touching source.

## Progress and a third correction (2026-08-24, session 2 continued)

Landed on `sdk-2.4`: `alarm.o` (`InitAlarm`) and `libosd.o`
(`InitExecPS2`), commit 89eb25e. Both matched the "build once,
3.0.3-identical" claim above -- confirmed via `scripts/memberdiff.py`
against the real 2.4 reference: `.data` and all four shared syscall-
trampoline helpers (`setup`/`Copy`/`kCopy`/`GetEntryAddress`, byte-
identical between the two objects too) landed EXACT; the two public
entry points each have one accepted residual (a loop the reference
counts up and both available compilers count down regardless of for/
do-while spelling -- same class as eeloadfile.c's already-documented
finding, not a new lever).

**Correction: `exit.o` isn't a third independent "build once" win --
it depends on `klib.o`'s own diff-forward work.** `exit.o`'s
`SetArg`/`TerminateLibrary` tail-call five raw syscalls
(`_Exit`/`_LoadExecPS2`/`_ExecPS2`/`_ExecOSD`/`_InitTLB`) that the
2.4 reference's own `klib.o` already carries (confirmed: `ar p
libkernl.a klib.o | objdump -t` lists all five as real 4-instruction
global functions) -- but our current `klib.c` doesn't have them yet;
it still has the pre-move public `Exit`/`LoadExecPS2`/`ExecPS2`/
`ExecOSD` at the same syscall numbers (`_Exit`=4, `_LoadExecPS2`=6,
`_ExecPS2`=7 per this file's own API-NOTES.md cross-reference;
`_ExecOSD` likely 123, same slot the current public `ExecOSD` already
uses; `_InitTLB`'s number not yet found). Landing `exit.o` for real
means: add the five underscore-prefixed raw syscalls to `klib.c`,
remove/rename its four now-relocated public versions, and find (or
add) `_kExecArg`, a new external data symbol `SetArg` reads that
nothing in the tree defines yet. Do this as part of `klib.o`'s own
already-scoped diff-forward pass (bucket above), not as a standalone
task -- the SetArg/TerminateLibrary/public-wrapper C logic itself
*is* independently tractable (traced in full from the object, not
attempted here) once klib.c has somewhere to call into.

**New-at-2.4 members needing a from-scratch scoping pass (2):**
`diei.o`, `initsys.o` -- no 2.0 equivalent, and their 2.4 content
differs from 3.0.3's, so a 3.0.3-identical build isn't a shortcut here
the way it is for alarm/libosd/exit.

`padstub.o` stays absent, same as at 2.0 (no counterpart exists at any
later vintage). See `../freesce-docs`-adjacent `SDK24-PLAN.md` for how
this fits alongside the graph/dma/pc/pad/cdvd/vu0 side of the same
sdk-2.4 convergence effort.

## Progress, 2026-08-25: klib.o's first real 2.4 work

Landed on `sdk-2.4` (66acf51): the first real diff-forward work on
klib.o itself, aap having set the priority for this branch as
"libkernl has to be right; the other five libraries can stay
non-byte-exact 2.4 for now." Confirmed via extracted-object diff
against the real 2.4 reference (`/usr/local/sce_24/ee/lib/libkernl.a`,
klib.o = 138 names vs 2.0's 137, `.text` exactly 138*16=0x8a0 bytes at
both vintages -- confirmed every function, old and new, is still a
plain 4-instruction `li $v1,N; syscall; jr $ra; nop` trampoline, no
structural surprises):

- **SetAlarm/ReleaseAlarm/iSetAlarm/iReleaseAlarm move back into
  klib.o**, renumbered 252/253/-254/-255 (2.0's 24/25/-30/-31 gone
  outright -- confirmed nothing in the real klib.o uses that number
  range any more). The real 2.4 intr.o no longer defines these four at
  all (confirmed via the same extracted-object technique: intr.o still
  has EnableIntc/DisableIntc/EnableDmac/DisableDmac + i-variants, just
  not the alarm functions) -- so the DIntr/EIntr-wrapper split that
  justified shipping them as their own tiny members
  (`_SetAlarm.c` etc.) no longer applies at 2.4. Removed from intr.c,
  the four tiny members retired (git history has them).
- **`_InitTLB` (130) added**, brand new, no 1.0/2.0 counterpart. Dead
  code for now -- nothing in the tree calls it yet. It's the 5th raw
  syscall exit.o's real TerminateLibrary logic will need (alongside
  _Exit/_LoadExecPS2/_ExecPS2/_ExecOSD), per the already-documented
  exit.o dependency below.
- **`__ps2_klibinfo__` corrected**: "PsIIlibkernl2000" -> 
  "PsIIlibkernl2540" (not "...2400" -- confirmed via `objdump -s`
  against the real klib.o's `.data`). One more data point for
  SDK24-PLAN.md's "mixed tree" caveat about this reference disc
  already carrying 2.5-era content in places.

memberdiff.py: 118/121 functions exact (the 3 that aren't --
SetGsCrt, SetAlarm, iSetAlarm -- are the SAME already-documented
uint16_t/short width-safety residual class from klib.o's original 1.0
landing, not a new issue). `.data` now matches byte-for-byte (16B,
confirmed by raw hex dump, not just memberdiff's size-only check).
Full `make all` builds clean (both libkernl.a and libkernl_sky.a); IRX
toolchain tests pass.

**klib.o is still NOT fully 2.4-landed.** Three more name changes are
confirmed from the same extracted-object diff but deliberately NOT
applied yet, each because the real replacement lives in a sibling
member that hasn't had its own 2.4 diff-forward pass:

- `Exit`/`LoadExecPS2`/`ExecPS2`/`ExecOSD` -> `_Exit`/`_LoadExecPS2`/
  `_ExecPS2`/`_ExecOSD` (same slots) -- already-documented, coupled to
  exit.o's real SetArg/TerminateLibrary logic (see the "third
  correction" section above). Not touched again this pass.
- `iSuspendThread` -> `_iSuspendThread` (slot -56 unchanged) -- NEWLY
  FOUND. The real 2.4 thread.o *does* gain a public `iSuspendThread`
  (confirmed present there, unlike intr.o's alarm functions), but its
  real logic hasn't been reversed -- thread.o's own 15-carryover-bucket
  diff-forward pass owns this, not klib.o's.
- `print` -> `_print` (slot 117 unchanged) -- NEWLY FOUND. No member
  anywhere in the real 2.4 libkernl.a exports a public `print`
  wrapper any more (checked all 22 members). Its sole current caller
  in this tree, glue.c's `print(buf)`, has **no relocation at all** in
  the real 2.4 glue.o (confirmed via `readelf -r`) -- meaning
  glue.o's own 2.4 diff-forward pass changes that call site's shape
  entirely, not just the callee's name. Not chased further this pass.

Renaming any of these three now (without the paired sibling-member
work) would either break the build (duplicate `SetAlarm`-style
conflict does NOT apply here since these are all distinct names with
no current second definition) or silently drop a still-live public
API name with nothing replacing it -- same tradeoff exit.o's own
non-landing already established as unacceptable. Left as-is,
documented, for whoever picks up exit.o/thread.o/glue.o next.

## Progress, 2026-08-25: thread.o's ring-buffered defer queue

Landed on `sdk-2.4` (a690dd5), same session as klib.o's partial pass
above -- picked next because it directly resolved that pass's
`iSuspendThread` finding. Confirmed via extracted-object diff against
the real 2.4 thread.o: a genuine redesign, not a rename pass.

2.0's `topArg` is a single pending `{cmd, id}` slot -- a real bug/
limitation, silently overwritten if a second interrupt-context defer
(`iWakeupThread`/`iRotateThreadReadyQueue`) lands before `topThread`
gets scheduled to drain the first. 2.4 replaces it with a 512-entry
ring buffer: `{int rdidx; int wridx; struct {u8 cmd, id;} q[512];}`
(`.bss` grows from 1036B to 2064B -- confirmed via `readelf -S`/`nm`
address-gap analysis before writing any source, then confirmed
byte-exact once the struct matched). `topThread` masks-and-advances
`rdidx` (`& 0x1ff`) each wakeup to find its slot instead of reading
`topArg` directly; the three producers (`iWakeupThread`/
`iRotateThreadReadyQueue`/new `iSuspendThread`) claim a slot via
`wridx` the same way before writing `cmd`/`id` and signalling -- safe
without locking since all three only ever run from interrupt context,
already serialized on real hardware (no new synchronization primitive
needed, confirmed no new external relocations in any of the three).

**`iSuspendThread`** is the brand new third producer (cmd 2), same
shape as `iWakeupThread` including the current-context probe (raw
syscall -47) and interrupt-syscall fallback (`_iSuspendThread`, -56 --
same slot klib.o's own `iSuspendThread` used to own, confirmed via the
klib.o pass above). Resolves that pass's open finding: klib.o's raw
slot renames to `_iSuspendThread`, moved to its own tiny member
`_iSuspendThread.c`, same split as `_iWakeupThread.c`/
`_iRotateThreadReadyQueue.c` (now 3 of a kind). Old public
`iSuspendThread` removed from klib.c.

Verified via `scripts/memberdiff.py`: `.data`/`.rodata`/`.bss` all
byte-exact (4B/34B/2064B). `topThread` and `iRotateThreadReadyQueue`
land fully **EXACT** -- the struct-layout change was the entire real
content delta; the dispatch/enqueue shape itself (the `switch`,
the "if(success){...}" guard idiom) carries over unchanged from the
already-landed 2.0 source, confirmed by matching "Milestone 1.5 intr.o
+ thread.o RESULTS" below verbatim. `InitThread` hits the reference's
exact instruction count (54/54) with the SAME register/branch-layout
residual 2.0 already had (reference puts the success path as a forward
branch target and the failure path as the fallthrough; our C's natural
"if (success) {...}" idiom compiles the opposite way around -- present
at 2.0 too, not a new gap). `iWakeupThread`/`iSuspendThread` both carry
the SAME already-documented `_fs_sc1()` clobber-conservatism gap
`iWakeupThread` already had at 2.0 (gcc can't prove the raw syscall's
inline asm leaves `$a0`/tid unclobbered, so it saves a defensive copy
the reference's hand-tuned trust in the real syscall ABI doesn't need)
-- not a new issue, same shared-helper tradeoff already accepted
there, left untouched for the same reason (fixing `_fs_sc1` risks every
other already-landed byte-exact caller). Full `make all` builds clean.

## Progress, 2026-08-25: intr.o's QueryIntrContext + DIntr/EIntr factor-out

Third member this session, same day as klib.o's partial pass and
thread.o. Confirmed via extracted-object diff against the real 2.4
intr.o:

- **New: `QueryIntrContext`** (already declared in eekernel.h, first
  function in the object). Reads COP0 Status, returns whether
  Status.IE (bit 0) is clear -- 4-instruction body (`mfc0; xori; jr;
  andi` in the delay slot), no prior art anywhere in the tree.
- **EnableIntc/DisableIntc/EnableDmac/DisableDmac grow by one
  instruction each** (100B -> 104B): the inlined `di\n\tsync.p`-spin-
  loop and bare `ei` are replaced by calls to the already-existing
  `DIntr()`/`EIntr()` (`DIntr.c`/`EIntr.c`, already in `KERNLFUNCS` for
  other callers, confirmed their C already implements the exact same
  `_fs_eie()`-gated spin loop). The `flag = _fs_eie(); if (flag) ...`
  gate structure itself is untouched -- only the two inlined asm blocks
  become `jal`s. The six i-variants are unchanged (same 32B/8-
  instruction shape at both vintages, confirmed via size match).

**Methodology finding, useful for the rest of Milestone 2:** verified
against the REAL SDK-2.4 compiler (`/usr/local/sce_24/ee/gcc/bin/
ee-gcc`, 2.96-ee-001003-1 -- native on this host, see
[[ps2-re-objdump-works-on-host]] for the `-B<scratchdir>` `as`/`ld`
fix needed), not the 990721 parity compiler `memberdiff.py` defaults
to. Under 990721, the four wrappers scored a messy "ratio 0.50" (heavy
register reordering, hard to read as a real problem or not) --
switching to the vintage-matched compiler for this **new-at-2.4**
content (not a carryover) dropped that to a clean 24/26-instruction
match with exactly two understood residual classes: a COP0-read
register-choice residual (this exact file's own 2.0 landing already
tried bundling the `mfc0`+mask into one atomic asm block and reverted
because it made things worse -- see "Milestone 1.5 intr.o + thread.o
RESULTS" above; not re-attempted) and one `beqz`-vs-`beqzl` branch-form
choice tied to delay-slot-fill scheduling. `QueryIntrContext` itself
and all four i-variants land fully **EXACT** under the 2.4 compiler.
Same principle SDK24-PLAN.md's own "use the archive's own vintage
compiler only for content that actually changed" note already
established for graph001/graph002 and alarm.o/libosd.o -- worth
reaching for by default whenever a Milestone 2 member's diff turns out
to be genuinely new content rather than a reshuffled carryover. Full
`make all` (via freesce's own default toolchain, unaffected by which
compiler was used for verification) builds clean.

## Progress, 2026-08-25: cache.o's DIntr/EIntr factor-out

Fourth member this session, same day as klib.o/thread.o/intr.o. Same
pattern as intr.o's landing, applied to `SyncDCache`/`InvalidDCache`:
confirmed via extracted-object diff against the real 2.4 cache.o
(`.text` +16B, 2 new external relocations -- exactly the two new `jal`
targets) that the inlined `di\n\tsync.p`-spin-loop and bare `ei` are
replaced by calls to the already-existing `DIntr()`/`EIntr()`. The
`flag = _fs_eie(); if (flag) ...` gate is untouched.
`_sceSDC`/`_sceIDC`/`iSyncDCache`/`iInvalidDCache` (the shared cache-
walk helpers and their interrupt-context tail-calls) are unchanged --
identical sizes at both vintages, confirmed before touching source.

Verified via `scripts/memberdiff.py` with the 990721 parity compiler,
NOT the real 2.4 compiler this time: tried it (per intr.o's finding
above) and it did WORSE here (`_sceSDC`/`_sceIDC` came out 38
instructions against the reference's 40, `iSyncDCache`/
`iInvalidDCache` grew too) -- because unlike `QueryIntrContext`, most
of this file's content (the cache-walk helpers) is an UNCHANGED
CARRYOVER, not new-at-2.4 content, so SDK24-PLAN.md's own "vintage
compiler only for genuinely new content, the established parity
compiler for carryovers" rule points back to 990721 here. `_sceSDC`
and `iSyncDCache` land fully **EXACT** under 990721.
`SyncDCache`/`InvalidDCache` carry only the same already-accepted
COP0-read register-choice residual class documented for intr.o's
wrappers above (this project already tried and reverted a bundling fix
for this exact class -- not re-attempted).

**Tooling finding, worth knowing for the rest of Milestone 2:**
`_sceIDC`/`iInvalidDCache` scored non-exact (ratios 0.93/0.80) despite
being byte-identical -- confirmed by direct raw-hex comparison, not
guessed. Root cause is in `scripts/memberdiff.py`'s `norm()` branch-
masking regex, not this landing: for a `jal`/`j` to a STATIC (same-TU)
function, objdump prints the resolved absolute target as a BARE hex
number before the `<sym+off>` (e.g. `jal 140 <_sceIDC>`), and whether
that bare number happens to render with or without SCE's own archive
carrying a leading `0x` depends on details of how the two objects were
each produced -- `norm()`'s `0x[0-9a-f]+`->`X` pattern only catches
the `0x`-prefixed form, so a bare `140` vs `a8` (different only because
the two files place `_sceIDC` at different absolute offsets) slips
through unmasked and reads as a content difference when it isn't one.
Conditional branches (`bnez` etc.) already mask correctly via the
`<[^>]+>`->`<X>` step, which strips the offset labels regardless of
`0x` prefix -- only bare `jal`/`j` targets to local functions are
affected. Not fixed here (script edits weren't in scope for a member
landing), but worth remembering: a "ref N / ours N ins, ratio <1.0"
report on a function whose only visible diff lines are `jal`/`j` to a
same-file static helper is very likely this artifact, not a real bug --
confirm with a direct hex/objdump comparison before spending time
chasing it.

## Progress, 2026-08-25: glue.o's new sceResetttyinit

Fifth new-content member this session (after klib.o/thread.o/intr.o/
cache.o), landed after tty.o/deci2.o/iopreset.o's smaller passes.
Confirmed via extracted-object diff against the real 2.4 glue.o (16
functions vs 2.0's 17):

- **New `sceResetttyinit`** (first function in the object): `ttyinit =
  0` -- forces `write()`/`read()`'s next call to redo `sceTtyInit()`
  rather than reuse the old TTY link. This is the exact symbol
  iopreset.o's `sceSifSyncIop` needed and didn't have in the pass
  above -- resolved immediately by wiring `iopreset.c` to call it
  instead of the old `sceSifSetReg`+`sceTtyInit` pair, landing
  `sceSifSyncIop` **EXACT** (iopreset.o now 2/4 exact, up from 1/4).
- **VSync/VSync2** both gain a `DIntr()`/`EIntr()` bracket (with an
  explicit `sync` barrier between the write and the `EIntr()` check --
  missed on the first attempt, same barrier cache.o/intr.o's wrappers
  already establish, added once memberdiff flagged it) around their
  INTC_STAT writes, previously unconditional/unbracketed at 2.0.
- **sbrk's failure-path `ei`** gains the same `if(en)` gate its
  success path already had -- fixing the exact inconsistency this
  file's own 2.0-era comment already flagged as SCE's own.
- **putnum/get_mem_info** (2.0's two debug helpers, and `print`'s only
  caller) are gone entirely, confirmed absent from the real 2.4
  object -- removed, git history has them. This also resolves klib.o's
  own earlier `print`->`_print` finding: nothing calls the public name
  any more anywhere in the tree, consistent with the earlier pass's
  observation that the real 2.4 glue.o had no relocation to it.
- write/read/open/close/ioctl/lseek/isatty/fstat/getpid/kill/stat/
  unlink are all byte-identical to 2.0 -- confirmed via extracted-
  object diff. An early ref-vs-ref check of this file found several of
  these apparently "differing," which traced entirely to the same
  external-`jal`-label artifact cache.o's landing already documented
  (a bare `jal 0` target gets objdump-labeled by whatever symbol
  happens to sit at address 0 in *that* file, not the real callee
  name) -- not a real difference, confirmed once cross-checked against
  `close`/`ioctl`/`lseek`/`isatty`/`fstat`/`getpid` which have no such
  call and reported clean immediately.

Verified via `scripts/memberdiff.py`: 13/16 functions exact.
VSync/VSync2/sbrk carry the same already-documented COP0-read
register-choice residual class as cache.o/intr.o's landings -- not
new. One residual deliberately left unfixed and documented rather than
guessed at: the real object's second `EIntr()` call inside `VSync` is
a genuine tail call (`j EIntr`, not `jal`) whose return value silently
becomes `VSync`'s own return on that path, not `_FS_INTC_VB_ON`. Tried
writing that literally (`return EIntr();`) but the 991111 compiler
this tree builds against doesn't perform the sibling-call elision
needed to reproduce the exact bytes -- the same 990721-vs-991111
sibcall gap already documented for kprintf.o's `serialPutchar` probe
in [[freesce-re-method]] -- so kept the safer, unambiguously-correct
`if(flag) EIntr(); return _FS_INTC_VB_ON;` shape instead of committing
to an unverified behavioral rewrite. Full `make all` builds clean.

## Progress, 2026-08-25: filestub.o's semaphore layer + _sceCallCode (partial)

Sixth new-content member this session, and by a wide margin the
biggest: 12 -> 39 functions, ~1750 -> ~3500 `.text` instructions.
Where every other Milestone 2 member so far has been "swap di/ei for
DIntr/EIntr" plus a handful of new thin functions, filestub.o adds
several whole new subsystems at once: a semaphore layer, a generic
"path + fno" RPC dispatcher shared by many of the new functions, a
double-buffered async I/O completion scheme, and a power-off handler.
Scoped it as its own task rather than trying to finish it in one pass
-- landed the foundational pieces, documented the rest.

**New compiler-flag finding, likely to recur on other large 2.4
members:** the real 2.4 compiler (2.96-ee-001003-1) sibcalls (`j
callee` instead of `jal callee`/`jr $ra`) *any* `return f(x);`-shaped
function at `-O2` by default -- confirmed with a two-line isolated
test, independent of `-mno-abicalls`. But several of filestub.o's
real thin wrappers (`sceRemove`/`sceRmdir`/`sceDelDrv`/`sceChdir`/
`sceUmount`, all `return _sceCallCode(x, fno);`) do NOT sibcall in the
reference object -- a plain call+return. Building with
`-fno-optimize-sibling-calls` added to memberdiff.py's extra args
makes the wrappers match; without it they all false-diff as
"ONLY IN OURS"-shaped garbage (0.57 ratio, totally different
instruction count) even though the actual dispatch logic is correct.
Contrast: `iopheap.o`'s `sceSifFreeIopHeap` (landed earlier this
session) genuinely *is* a sibcall in the reference, at the same `-O2`
with the same flags, no override needed -- so this isn't "the 2.4
compiler never sibcalls," it's file-specific, and worth checking for
on any future member with trivial one-line dispatch wrappers.

**New .data-placement finding:** with this same 2.4 compiler, a
`static`/global with *no* initializer lands in `.bss` (or COMMON, for
a non-static global) even when the real reference has it in `.data`.
An explicit initializer -- even `= 0` -- is what forces `.data`
placement (confirmed with a 4-line isolated test: `static int a;` ->
`.bss`, `static int b = 0;` -> `.data`). Four of filestub.o's new
statics (`_sceFs_q`, `ee_retbuf_sel`, `_fs_rcv_bufdbl`, `_fswildcard`)
needed `= 0` added purely for this reason, not because their true
reset value is otherwise significant.

Confirmed via extracted-object diff + `scripts/memberdiff.py`
(`KERNL_CC=<2.96-ee-001003-1> -fno-optimize-sibling-calls`) against
the real 2.4 filestub.o:

- **Semaphore layer, new:** `_sceFsIobSemaMK` lazily creates
  `_fs_iob_semid`/`_fs_fsq_semid` (one `CreateSema` call each, but the
  SAME `SemaParam` struct on the stack is reused for both without
  re-initializing between calls -- confirmed from the object, not
  assumed); `_sceFsSemInit`/`_sceFsWaitS`/`_sceFsSigSema` do the same
  lazy-create-then-Wait/Signal shape for the single general-purpose
  `_fs_semid` mutex. All maxCount=1/initCount=1 (plain mutex shape).
  Logic and `.data` offsets (0x8c/0x90/0x94, recovered from the
  object's own retained local symbol table -- SCE's real names, not
  guessed) confirmed correct; `.data` section is now fully EXACT
  (156B, up from 16B, once `_sceFs_q`/`ee_retbuf_sel`/`_fs_rcv_bufdbl`/
  `_fswildcard` were added ahead of the existing statics to get the
  offsets to line up). Instruction-level register scheduling on these
  four functions (frame size 48B ours vs 64B ref, where `sd $ra`
  lands relative to the guard branch) is a residual -- tried an
  explicit temp variable for `CreateSema`'s return value, no change;
  accepted after the usual two honest attempts, same policy as
  `_lf_version`'s residual in eeloadfile.o.
- **`_sceCallCode`, new:** the shared "path + fno" RPC helper backing
  five of the new thin wrappers. Confirmed via the object: request
  buffer is `[0..3]`=a fresh per-call completion semaphore id
  (maxCount=1/initCount=0, starts locked), `[4..7]`=pointer to a local
  reply word on this function's own stack, `[8..11]`=4 (the reply
  size), `[12...]`=NUL-terminated path (cap 1023B+NUL, same
  truncation shape sceOpen's path copy already had at 2.0). Wraps the
  call in the `_fs_semid` mutex but releases it right after the RPC
  call returns -- *before* waiting on the per-call completion
  semaphore -- so other `_sceCallCode` callers aren't blocked on this
  one's IOP round trip. Polls the reply buffer's first word
  (uncached, `0x20000000 | addr` -- same idiom `fs_read_intr` already
  used at 2.0) before deciding whether to actually `WaitSema`.
  `sceRemove`(fno 6)/`sceRmdir`(8)/`sceDelDrv`(16)/`sceChdir`(18)/
  `sceUmount`(21) all confirmed functionally exact once
  `-fno-optimize-sibling-calls` is applied -- the only remaining diffs
  are the known `jal`-target address-0 relocation-mislabeling false
  positive ([[freesce-re-method]]) and, on `sceUmount` alone, a
  missing trailing pad `nop` that's purely an artifact of it currently
  being the last function in the file (will self-resolve once more
  functions are appended after it).
- **`new_iob`/`get_iob`:** the 2.0 `di; sync.p` / `ei` bracket is
  replaced by `WaitSema`/`SignalSema(_fs_iob_semid)` -- same migration
  *shape* as the DIntr/EIntr swaps landed elsewhere in libkernl this
  session, just semaphore-based instead of interrupt-based. `_iob`
  itself grew 16 -> 32 entries, confirmed via the object's `.bss`
  spacing (exactly 512B before `_cd`, `struct Iob` still 16B). Logic
  and the `_iob` base offset (0x1540, matches once `_rcv_data_rpc`/
  `_rcv_data_cmd` were sized and placed ahead of it) confirmed
  correct; not yet instruction-exact.
- **`sceFsInit`:** registers two brand-new SIF cmd handlers,
  `_sceFs_Rcv_Intr` (fno 0x80000011) and `_sceFs_Poff_Intr` (fno
  0x80000013), under a `DIntr()`/`EIntr()` bracket -- the familiar
  mechanical-gating pattern, `en = DIntr(); ...; if (en) EIntr();`.
  The fno=0xff version-handshake RPC (2.0: no payload) grows an 8-byte
  payload: a function-local static 2-word struct (SCE's own name,
  recovered from the object's retained symbol table as
  `rcv_adr.30` -- the `.NNN` suffix is GCC's disambiguation for a
  function-scope static, confirming it's local to `sceFsInit` itself,
  not file-scope) holding the addresses of both halves of the new
  2176B `_rcv_data_cmd` double-buffer (1088B each). The RPC reply's
  second word (whether the IOP wants double buffering) lands in the
  new `_fs_rcv_bufdbl`; its first word (the version, same 4 bytes 2.0
  compared) lands in `_fsversion` via an uncached read instead of
  2.0's `memcpy`. High-level logic reversed and believed correct
  (115/124 instructions match in shape); not yet byte-exact -- a real
  register-allocation delta (48-byte-larger frame in the reference),
  not just scheduling, and partly blocked on `_sceFs_Rcv_Intr`/
  `_sceFs_Poff_Intr` not being real functions yet (their addresses are
  taken here but they're empty placeholder bodies for now).

**Left deliberately unstarted, not guessed at (at that point):**
`_sceFs_Rcv_Intr` (900B -- the real interrupt-driven async read/write
completion handler, replacing `fs_read_intr`) and `_sceFs_Poff_Intr`
(44B) got empty placeholder bodies purely so the tree keeps linking;
`scePowerOffHandler` (already declared in sifdev.h) is entirely
unwritten; `sceOpen`/`sceClose`/`sceLseek`/`sceRead`/`sceWrite`/
`sceIoctl` are still verbatim 2.0 bodies, still using the 2.0-only
`_rcv_data`/`_intr_data` buffers (kept at the end of the statics block
specifically for them) rather than the new semaphore/double-buffer
scheme `sceFsInit` above now sets up; 15 more brand-new functions
(`sceMkdir`, `sceFormat`, `sceAddDrv`, `sceDopen`, `sceDclose`,
`sceDread`, `sceGetstat`, `sceChstat`, `sceRename`, `sceSync`,
`sceMount`, `sceLseek64`, `sceDevctl`, `sceSymlink`, `sceReadlink`,
`sceIoctl2`) are entirely unwritten, though all already have real
signatures in `sifdev.h`. `.rodata` (109B) and the remaining `.bss`
tail are consequently still unresolved. Both the shipping 990721
compiler and the 2.4 compiler build the file clean (only the expected
"used but never defined" would-be warnings, silenced by the
placeholder bodies).

## Progress, 2026-08-25 (continued): sceClose/sceLseek/sceOpen/sceWrite migrated

Same session, resuming after a real SDK 2.4.2 disc was found at
`/u/aap/lib/ps2` (DTL-S2324, Dec. 2001, proper one-fn-per-.o
`libkernl.a` unlike the merged 22-member `/usr/local/sce_24` -- see
[[ps2-sdk-242-disc-found]]). Spot check: filestub.o's 39 functions are
identical in name between the two, and 34 of 39 are byte-size-
identical too; only `sceFsInit`/`sceRead`/`sceIoctl`/
`scePowerOffHandler`/`_sceFs_Rcv_Intr` differ (`.bss` differs by
exactly 1088B, one buffer-half). Conclusion: kept building against
`sce_24` for consistency with everything already landed, since the
overlap is total for everything reversed so far -- flagged the 5
differing functions for a direct 2.4.2 cross-check when reversing
them, not yet done.

Landed `sceClose` (fno 1, commit 79df6db): direct semaphore-scheme
port of the 2.0 shape, request payload shifts from offset 4 to
12/16 (fd, iob index), EXACT logic (96/96 instructions, register-
scheduling residual only) -- iob->flag updates now happen under the
general `_fs_semid` mutex like the RPC call itself, released together.
Return value clamps a non-negative reply to plain 0 (confirmed via
`slt`+`movn` in the object).

Landed `sceLseek` (fno 4, same commit): same shape plus a genuinely
new piece -- an `SCE_NOWAIT` (`iob->flag&0x8000`) request gets
registered into a new 32-slot async-completion queue (`_sceFs_q`,
guarded by its own `_fs_fsq_semid`, separate from the general mutex)
instead of being waited on, returning 0 immediately after dispatch.
140/142 instructions. This pass also corrected two placeholder statics
found wrong while tracing it: `_sceFs_q` is a real 32-entry `int`
array, all `-1` (confirmed from the object's raw `.data` bytes, not
guessed) -- not the opaque byte blob it had been declared as; and
`_fswildcard` is a `const char *` into `.rodata` (confirmed via
`.rel.data`, same "...." string `eeloadfile.o`'s `_lf_wild` already
established), not a plain flag word.

Landed `sceOpen` (fno 0, same commit): gains an optional 3rd `mode`
argument (`sifdev.h`'s declaration updated to `...`, matching the
POSIX `open()` convention), masks the wire flag with `0x6fffffff` (2.0
used `0x0fffffff` -- confirmed from the object's mask constant, a real
vintage difference not a typo), and moves `iob->flag`/`iob->fd`
updates to the separate `_fs_iob_semid` lock (the general mutex is
already released by then). Real, not-just-scheduling residual
(170/162 instructions): this compiler's `...` prologue spills 6 GPRs
*and* 4 FPRs, but the reference spills only the 6 GPRs (and reads back
just one of them) -- tried a plain fixed-arity 3-int definition and an
old-style K&R definition too, neither reproduces the GPR-only shape
this compiler ever produces, so kept the behaviorally-correct ISO
`...`+`va_arg` form and accepted the gap.

Landed `sceWrite` (fno 3, commit bf98f31): same shape as `sceLseek`
(NOWAIT -> `_sceFs_q` registration identical), plus `buf`'s address is
now sent in the request payload unconditionally, not only when
16-byte-aligned like 2.0. 178/176 instructions, scheduling residual
only.

## Progress, 2026-08-25 (continued further): sceRead + _sceFs_Rcv_Intr's structure

Same session, resuming after recording `_sceFs_Rcv_Intr`'s structural
findings above without implementing them. Reversed `sceRead`'s own
request side first (commit 9f661d8), as recommended -- turned out to
be a clean, direct application of the same semaphore-scheme shape
`sceLseek`/`sceWrite` already established (fno 2), plus one new piece:
an unconditional `sceSifWriteBackDCache(_send_data, 32)` flushing the
request itself before the RPC call, which 2.0 never did. No callback
pointer is passed to `sceSifCallRpc` any more -- 2.0's `fs_read_intr`
and its `_intr_data` argument are both gone, confirming the earlier
guess that the real completion work moved entirely into
`_sceFs_Rcv_Intr`. 158/152 instructions, scheduling residual only.
`_intr_data` (2.0's other leftover buffer, only ever used by
`fs_read_intr`) is now fully dead and removed.

With `sceRead`'s request side as a concrete anchor, landed
`_sceFs_Rcv_Intr`'s confirmed structure for real (same commit): buffer-
half selection via the new `ee_retbuf_sel` (resolving its real purpose,
guessed at but unconfirmed when first declared), the 16B generic
header + `memcpy`, the 25-way switch on a completion-shape selector
(recovered from the `.rodata` jump table), and a tail keyed on the
header's result-word SIGN -- non-negative IS the semaphore id to
`iSignalSema()` directly; negative is `-id` for a NOWAIT completion,
scanned for in `_sceFs_q` and cleared (`-1`) instead of any signal,
matching `sceRead`/`Write`/`Lseek`'s own NOWAIT registration exactly.
One switch case is fully confirmed: selector 2 (`sceRead`'s own fno)
reproduces 2.0's `fs_read_intr` *exactly*, just at every offset +20 --
strong, mechanical confirmation that the two really are the same
logic moved into a shared handler. The other 4 distinct jump targets
the table names (selectors 11, 12, 23/25/26) are left as an
unconfirmed no-op `default`, matching every genuinely-unhandled
selector -- real content gap, not scheduling (90/226 instructions),
but safe for now since nothing that would exercise them (`sceGetstat`,
`sceReadlink`, etc.) is written yet. Suspected (not confirmed)
mappings noted in the structural-findings section above still stand:
selector 12's 64B bulk copy matching `sizeof(struct sce_stat)` is the
strongest lead for a future session picking this back up.

## Progress, 2026-08-25 (continued further still): sceIoctl -- MILESTONE, .data+.bss both EXACT

Landed `sceIoctl` (fno 5, commit f7d7fa3), completing the migration of
all 12 of `filestub.o`'s original 2.0 functions to their real 2.4
shape. Real new cmd handling, not just a payload reshuffle: cmd 1 (was
`SCE_FS_EXECUTING` via `sceSifCheckStatRpc`) is now a purely local
check -- scans `_sceFs_q` for any pending (non -1) entry under
`_fs_fsq_semid`, confirming the earlier guess that the whole NOWAIT/
queue infrastructure replaced the old IOP round-trip for this query
too. cmd 2/3 are new: a word (cmd 2) or doubleword (cmd 3) read of the
same field at offset 16 into the currently-selected `_rcv_data_cmd`
half via `ee_retbuf_sel` -- likely a last-transfer size query at two
widths, matching `sceLseek64`'s probable need for a 64-bit variant.
Every other cmd (0 included) is a general passthrough: if `arg` is
non-NULL, a fixed 1024 bytes are copied from it into the request
(confirmed from the object: always exactly 1024, not sized to
whatever the specific cmd actually needs). No NOWAIT path at all --
ioctls are always synchronous. 202/222 instructions, same
register-scheduling residual class as everything else this session.

**`.data` (156B) and `.bss` (6144B) are now both fully byte-exact.**
`_rcv_data` (2.0's last leftover buffer) and the now-dead
`sceSifCheckStatRpc` extern are removed. The file's sprawling
incremental header comment was consolidated into a single milestone
summary pointing back here for detail, rather than continuing to grow
unboundedly.

**Session tally:** klib.o (partial), thread.o, intr.o, cache.o, tty.o,
glue.o, sifcmd.o, kprintf.o, sifrpc.o (mostly), iopheap.o,
eeloadfile.o (mostly), iopreset.o (partial), deci2.o (free) all landed
per the earlier progress notes; `filestub.o` (large, ongoing) now has
all 12 original functions plus every new piece of core infrastructure
they route through (the semaphore layer, `_sceCallCode`, the 32-slot
`_sceFs_q` NOWAIT queue, `_sceFs_Rcv_Intr`'s confirmed structure) fully
landed, with `.data`+`.bss` both EXACT. Twenty-two commits total this
session across `freesce_24` and `docs`. Remaining in `filestub.o`:
`scePowerOffHandler`/`_sceFs_Poff_Intr` (entirely unstarted),
`_sceFs_Rcv_Intr`'s 4 remaining switch cases, and 16 brand-new
functions (sceMkdir/sceFormat/sceAddDrv/sceDopen/sceDclose/sceDread/
sceGetstat/sceChstat/sceRename/sceSync/sceMount/sceLseek64/sceDevctl/
sceSymlink/sceReadlink/sceIoctl2 -- all already have real `sifdev.h`
signatures). `.rodata`'s 104B jump table is understood but its bytes
aren't emitted by any C construct yet, so `.rodata` itself is still
not byte-exact. Remaining Milestone 2 carryover bucket beyond
`filestub.o`: `tlbfunc.o` (re-scoped, real restructuring),
`diei.o`/`initsys.o` (from-scratch), and `exit.o` (still coupled to
`klib.o`'s own remaining Exit-family rename).

## Progress, 2026-08-26: filestub.o COMPLETE -- all 39 functions, all sections EXACT

Finished the member in one sitting (freesce_24 commits 09e772d,
fe19840). Two stories: a major methodology correction, then the
remaining 13 functions.

**The parity compiler was wrong all along.** The 2026-08-25 passes
verified filestub.o's 2.4 content with the 2.96-ee-001003-1 compiler
plus `-fno-optimize-sibling-calls` (see the now-corrected finding in
[[freesce-re-method]]). The discriminating observation: the reference
sibcalls `_sceFsSigSema` (a FRAMELESS `j SignalSema`) while calling
the value-returning `sceRemove`-family wrappers with a plain
jal+frame -- and 2.96 produces sibcalls for BOTH shapes at -O2 and
NEITHER with the flag, so no 2.96 configuration can produce the
reference. 2.9-ee (990721/991111, identical output here) produces
exactly the reference's asymmetry as its default behavior: the
criterion is value USE (a void-context tail call sibcalls
framelessly, extern or static callee alike; a value-returning one
never does -- confirmed by 4-way isolated test). Rebuilding with the
project's default 990721 parity compiler and NO special flags:
`get_iob`/`_sceFsSigSema`/`sceFsReset` went EXACT immediately, every
other function tightened sharply, and the systematic "reference has
bigger frames and more callee-saved registers" residual that the
earlier passes had accepted as register-allocation texture
evaporated -- it was a compiler-vintage artifact. Also ruled out
along the way: the SN Systems ProDG 2.95.2/2.95.3 cc1.exe builds
(runnable under wine; `sq/lq $31` save convention, wrong ABI), and
`/usr/local/sce_24`'s own gcc-lib "2.95.3" native cc1, which is a
mislabeled copy of 2.96 (self-identifies as such via `-V 2.95.3`).
Implication for the OTHER 2.4 members landed earlier: any accepted
frame-size/callee-saved-count residual from the 2026-08-25 passes
(intr.o's landing note explicitly recommended the 2.96 compiler for
new content!) deserves a 990721-vs-2.96 recheck in a future pass --
several "accepted residuals" may dissolve the same way filestub's
did.

**New findings landed with the completion:**
- `_sceFsWaitS` takes the caller's wire fno as a (unused) int
  parameter and returns 0 -- every caller's `li $a0,<fno>` delay-slot
  load is a real argument (sceOpen passes literal 0,
  scePowerOffHandler 27), not scheduling noise.
- `scePowerOffHandler`/`_sceFs_Poff_Intr` landed (the latter EXACT):
  register/deliver a power-off callback via `_sif_FsPoff_Data` (a
  real two-pointer struct now), the handler reading through its harg
  parameter, with SCE's raw trailing `sync; ei` kept as-is.
- `_sceFs_Rcv_Intr` essentially complete (224/226): the 16-byte
  header is read as FOUR separate 4-byte memcpys (the lwl/lwr
  word-pair pattern; a single 16-byte memcpy compiles to ldl/ldr
  dword pairs instead -- isolated-test confirmed), and all five
  completion shapes are implemented. **Selector == wire fno, proven:**
  case 11 copies exactly sizeof(struct sce_dirent)=324 to the stashed
  pointer (sceDread), case 12 exactly sizeof(struct sce_stat)=64
  (sceGetstat), cases 23/25/26 are the 1024-capped variable copy
  (sceDevctl/sceReadlink/sceIoctl2).
- **`.rodata` went EXACT (109B)** once `_fswildcard`'s definition was
  moved after `_sceFs_Rcv_Intr` (its "...." string follows the jump
  table, fixing emission order). Since the 25-entry table is emitted
  by the compiler FROM the switch, .rodata-exactness is machine proof
  the switch's case structure matches SCE's source.
- All 13 remaining functions landed: sceIoctl2 (fno 26, keeping SCE's
  dead `[1052]` store), sceMkdir (7, a full _sceCallCode body
  duplicate plus a flag word), sceFormat (14, the 3088-byte request
  that finally explains _send_data's 3136B size), sceAddDrv (15,
  raw word passthrough, -1 failure returns unlike every sibling's
  -11, not declared in any SDK header we carry), sceGetstat (12) and
  sceChstat (13) -- which use a DIFFERENT path-copy idiom (u_char
  temp, plain bnez) than sceMkdir's direct-array-test (sll+bnezl):
  different SCE hands, reproduced per-function -- sceRename (17, two
  path copies, fixed 2060 ssize, truncation without clamping i),
  sceSync (19, sceOpen's frame slots with [12] stale), sceMount (20,
  NO NULL check on blkdevname where sceFormat HAS one), sceLseek64
  (22, 64-bit offset at [16], rsize 8), sceDevctl (23, unsigned
  length compares matching sifdev.h's uint32_t -- header types are
  load-bearing for codegen), sceSymlink (24) and sceReadlink (25).
- **Two more SCE fingerprints reproduced faithfully:** sceSymlink AND
  sceReadlink both call `_sceFsWaitS(17)` -- they were cloned from
  sceRename and the wait-code argument never updated. And sceDread's
  RPC-failure path calls WaitSema on the never-signaled completion
  semaphore (a deadlock + leak) where every sibling calls DeleteSema
  (landed in 09e772d).
- `_fs_version` gained its real 2.4 body (36/36, 0.94): the "...."
  wildcard escape on either side, result normalized to 0/1 --
  eeloadfile.o's _lf_version pattern exactly, and the consumer that
  explains `_fswildcard`'s existence.
- The whole file was reordered into the reference object's .text
  order (scripted, verified by line-multiset comparison), which
  eliminated the handler forward declarations and put every
  definition where SCE's source must have had it.

**Final state:** all 39 functions present and verified against the
sce_24 reference under the default parity compiler with no special
flags; 4 functions (`get_iob`, `_sceFsSigSema`, `_sceFs_Poff_Intr`,
`sceFsReset`) fully EXACT and `.data`/`.rodata`/`.bss` all EXACT;
every other function within ±8 instructions with register-allocation
texture only -- the one substantive open item is sceOpen's `...`
prologue spilling 4 FPRs the reference doesn't (three C spellings
tried). Full `make all` clean. Possible future refinement, not a
correctness gap: a direct cross-check of the 5 functions where the
2.4.2 disc (DTL-S2324) differs from sce_24
(sceFsInit/sceRead/sceIoctl/scePowerOffHandler/_sceFs_Rcv_Intr).

### `_sceFs_Rcv_Intr` structural findings (2026-08-25, superseded -- implemented 2026-08-26, see above)

Spent the rest of this session's budget mapping this function's shape
rather than guessing an implementation -- it is the shared SIF cmd
handler (fno 0x80000011) for *every* async filestub RPC completion,
not just reads, so getting it wrong would be a central, hard-to-spot
bug. Confirmed from the object, not guessed:

- **Entry (a0 = the callback's own data pointer, `&_sif_FsRcv_Data`):**
  if `_fs_rcv_bufdbl` is set, reads a "which buffer half" selector out
  of `a0[3]` (offset 12) and saves it to the new `ee_retbuf_sel`
  (resolving that static's real purpose, guessed at but unconfirmed
  when first declared); otherwise defaults to half 0. Computes an
  uncached pointer into the selected 1088B half of `_rcv_data_cmd`
  (`_rcv_data_cmd + selector*1088`, `| 0x20000000`).
- **Generic header + copy:** memcpy's the first 16 bytes of that
  half into a local stack struct: `[0]`=result (negative = error,
  gates the rest), `[4]`=a switch value, `[8]`=a destination pointer,
  `[12]`=a length. If result >= 0, does `memcpy(dest_ptr,
  buffer_half+16, length)` -- this is where the actual read/whatever
  payload data lands in the CALLER's buffer; `dest_ptr` almost
  certainly traces back to something `sceRead` (or another async
  caller) put in its own request, not yet cross-referenced.
- **25-way jump table** (recovered from `.rodata`'s first 100B via its
  `R_MIPS_32 .text` relocations, resolving the "mystery jump table"
  finding from the earlier landing pass), switching on
  `header[4] - 2`, range-checked to `[0,24]` (so real values `2..26`):
  - value 2 -> a case doing TWO separate length-prefixed byte copies
    from two different offsets within the buffer half (likely a
    struct-plus-name shape, e.g. `sceDread`'s `sce_dirent` --
    unconfirmed).
  - value 11 -> an aligned/unaligned dispatch into a straight 32B bulk
    copy.
  - value 12 -> a 64B bulk copy done as two 32B chunks (64B is exactly
    `sizeof(struct sce_stat)` per `sifdev.h` -- strong candidate for
    `sceGetstat`/`sceChstat`'s real completion, unconfirmed).
  - values 23/25/26 -> a capped-at-1024-byte length-prefixed `memcpy`
    (candidate: `sceReadlink`'s bufsize-capped copy, unconfirmed).
  - every other value (most of the table, including value 2's
    immediate neighbors and the whole 13-21 run) -> falls straight
    through to shared cleanup with no extra work -- the generic
    16B-header memcpy above is already everything these need.
- **Tail (shared by every case):** if the request's semaphore id in
  the header was negative (the "queued via `_sceFs_q`" tag every
  NOWAIT request sets, see `sceLseek`/`sceWrite`'s landing above),
  scans `_sceFs_q` for the matching entry, clears it (`-1`), and does
  NOT signal any semaphore (the caller already returned 0 without
  waiting). Otherwise, presumably `SignalSema`s the real completion
  semaphore for a synchronous waiter -- this exact tail hasn't been
  fully traced past the `_sceFs_q` cleanup branch yet.
- **fno-to-switch-value mapping is NOT yet established** -- nothing
  observed so far proves `header[4]` equals the original request's
  `fno` directly (it's a separate field written by the IOP side, so
  it *could* be a different, filestub-internal completion-shape id
  that just happens to correlate with fno for the functions checked
  informally above). Needs cross-referencing against the actual
  fno each new function sends once those are individually reversed,
  not assumed from this table alone.

Next step for whoever picks this up: reverse `sceRead` fully first
(its own request-side fno/payload, not just this handler) since it is
the known, most complete case (jump value 2) and gives a concrete
anchor for both `header[8]`'s dest-pointer meaning and the tail's
semaphore-signal path in a case that's easy to test end-to-end.

## Progress, 2026-08-26 (continued): MILESTONE 2 MEMBER-COMPLETE -- all 22 members landed

One sitting (freesce_24 commits 42cd32b, b2fa246, 2907965, c1e0851,
16f0441) finished every remaining Milestone 2 member.  All 22 members
of the real 2.4 libkernl.a now have their 2.4-shape sources landed.

**Fully byte-exact members (8):** `deci2.o` (10/10 -- the 2.4 object
is byte-identical to 2.0's in every section AND all relocations;
verified end-to-end against the 2.4 reference directly, the first of
the wrongly-scoped "needs work" 15 to turn out genuinely free),
`initsys.o` (9/9 + .data, and the SHIPPED object is md5-identical to
SCE's since the installed toolchain IS the parity compiler),
`tlbfunc.o` (19/19 + .data 1612B + .rodata), `tlbtrap.o` (3/3,
re-verified after its symbols gained their 2.4 underscore prefixes),
`alarm.o` (5/5) and `libosd.o` (6/6) (both retroactively completed --
see the loop finding below), `exit.o` (9/9 + .data + .rodata), and the
empty `iopinfo.o`.

**The parity-compiler story settles properly.**  initsys.o pinned the
2.4-era builder: 2.9-ee-991111-01, the very compiler the SDK ships
(the 2.4.2 disc's own tool_chain/ee9911 is byte-for-byte that
version; its cc1 differs from freesce's rebuilt one only as a binary,
not in behavior).  A systematic recheck sweep of every landed member
under BOTH 990721 and 991111 confirmed 991111 >= 990721 everywhere,
dramatically so for the new-at-2.4 content (eeloadfile 2->7 before
the source work, iopheap 7->9, initsys 5/9->9/9).  Two refinements to
the toolchain notes: 991111 DOES emit frame-ful sibling calls
(_InitSys's tail into InitTLBFunctions) -- the old "991111's calls.c
gate refuses" claim held only for 1.0's serialPutchar probe shape --
and 991111 added `mips_r5900_lengthen_loops` (confirmed from the
ee-gcc repo diff between the two branches), the R5900 short-loop
erratum padder whose nops are visible verbatim in the references
(_lf_bind's delay-spin carries exactly its four pads; 3.0.3's diei.o
is 2.4's byte-identical code plus two of them -- the cleanest
same-source/two-compilers pair in the archive).

**New source-shape idioms that produced the exactness, all
transferable:**

- An UNSIGNED loop counter keeps SCE's install loops counting up
  (`li; sltiu; bnezl`); a signed one gets reversed to a `bgezl`
  down-count by 2.9-ee's loop optimizer.  Found in tlbfunc.o's
  InitTLBFunctions; instantly dissolved alarm.c's and libosd.c's
  documented "irreproducible up-count" residuals.
- A `void` setup()/helper (discarding the raw syscall's value) frees
  $v0 for the loop's comparison temp -- the last delta in those same
  three loops.
- InitTLB32MB keeps its TLB index pinned in $25/t9 as a LOCAL REGISTER
  VARIABLE, live ACROSS the raw-syscall calls -- legal because the
  4-instruction stubs clobber only $2/$3 and the kernel preserves the
  rest.  SCE clearly knew their own ABI; without the pin the function
  burns an extra callee-saved pair.
- Out-of-line arms at the function END, written as goto-label blocks
  after the main return (`goto wait; ... wait: spin; goto retry;`),
  are how the references' early-exit/retry/no-args layouts happen
  (diei.o's DIntr hunt mapped the pattern; _lf_bind then landed EXACT
  with it, and exit.c/initsys.c's guarded do-whiles are its cousins).

**exit.o + klib.o completion:** exit.o (SetArg marshals argc/argv into
the kernel arg area via a BYTE-copying kCopy variant, argc clamped to
15, strings packed from +64; TerminateLibrary tail-calls tlbfunc.o's
new InitTLB; Exit/LoadExecPS2/ExecOSD end in frame-restored sibcalls
to klib's renamed raw slots, ExecPS2 returns _ExecPS2's value) landed
9/9 EXACT first-try plus one idiom pass (the mixed pointer/direct
SysEntry access and a separate argv iterator, both filestub-era
lessons).  klib.o's remaining renames all done: _Exit/_ExecPS2/
_LoadExecPS2/_ExecOSD with exit.o, then print -> _print (glue.o's own
landing had already dropped the public name's last caller).  klib.o
verifies 123/126 -- every 2.4 name change is in; the 3 residuals are
the eternal SetGsCrt/SetAlarm/iSetAlarm width-safety class.

**tlbfunc.o details worth keeping:** the six 2.0 k-bodies are gone,
absorbed into `tlbsrc`, an 816-byte kernel blob Copy()'d to
0x80075000 (bytes transcribed from the reference, alarm.c srcfile
policy); InitTLBFunctions installs kCopy/blob/_kExitTLBHandler at
kernel entries 90/91/84, resolves 85..89 via GetEntryAddress, and
publishes `_kExecArg = GetEntryAddress(3)` -- the hook exit.o's
SetArg fills.  New public InitTLB dispatches GetMemorySize() ==
0x2000000 to InitTLB32MB (full TLB reprogram from three transcribed
entry tables + the public TLBInfo descriptor, Wired, zero-fill to 48
entries, "# TLB over flow (n)" kprintf/Exit(1) guards), else the raw
_InitTLB (130, now int end-to-end).  SetTLBEntry becomes a
range-checked (13..47) wrapper over new static _SetTLBEntry.

**diei.o** (42cd32b) is the one member landed non-exact: EIntr EXACT,
DIntr structural 0.67 after the deepest source-shape hunt of the
project (~25 spellings x 4 compiler binaries x flag sweeps; the two
survivors -- the entry triple's register roles and the duplicated
return's delay-slot arrangement -- are provably invariant under every
axis tried and sit in the same accepted texture class as elsewhere).
The hunt's byproducts (the goto-arm layout family, the padder
discovery, the 3.0.3 pads fingerprint) paid for it several times over
across the rest of the sitting.

**eeloadfile.o improved 2 -> 9 EXACT** (991111 + _lf_bind's
out-of-line wait/out blocks + _lf_version adopting filestub's proven
r=0/&& shape); the remaining structurals are the
_sceSifLoadModuleBuffer/sceSifStopModule twins (memcpy-expansion and
block-layout texture) and their jal-shift echoes.

**Where Milestone 2 stands now: MEMBER-COMPLETE.**  8 members fully
byte-exact; klib at 123/126; the rest structural at their documented
landing quality (sweep-confirmed, per member and per compiler:
cache 2/6, intr 5/9 incl. all i-variants, tty 3/7, thread 2/5,
iopreset 2/4, glue 13/16, sifcmd 7/16, sifrpc 3/22, kprintf 0/8
(exact counts, the varargs texture class), iopheap 9/11, filestub
4/40 + all sections EXACT).  The remaining residuals are texture
classes this file already documents per-member; the new idioms above
are the obvious tools for whoever wants to push any of them further.

## eestub.o reconstruction findings (recorded 2026-08-16)

- SCE's 1.0 C is GOTO-heavy.  sceLseek needed three out-of-line bodies
  each ending in `goto l_ret` to reproduce the ref's block order; the
  structured if/else-if spelling produced a different (semantically
  identical) tree.  get_dev is the same but its exact spelling (which
  label precedes the loop top) is still one step away -- the search
  narrowed it to "l_adv's p++ sits before the loop header" (see
  /tmp/getdev_variants.c V5).
- The Cygnus branch-likely (.l) forms come from reorg.c's annul-true
  slot fill: a conditional branch is converted to .l when its delay
  slot cannot be filled from the fallthrough.  sceOpen's `beql` (init
  == _nulldev) is the cascade of: op-local keeps v0 live across the
  dispatch -> the 0x10000000 constant lands in v1 -> the lui cannot
  hoist above `jalr v1` -> the slot stays empty -> reorg converts to
  beql + eagerly duplicates the lui into the slot (the nop at +0x5c).
  Reproduced by declaring the open call through a local fn pointer
  (op = dev->open) and putting dev->refcnt++ BEFORE the call.
- `extern void sceSifInitRpc(u_int)` (void, not int): a non-void
  prototype leaves a live result pseudo in v0 after the call, which
  changes the next constant's register (li v1 vs li v0).
- A vestigial block-scope `static int lflag[2]` (bss@0, 8 bytes) was
  needed for the .bss layout; its bss position proved SCE declared
  _iob/errno AFTER the early functions in the file.  Symbol name is
  lflag.N where N is cc1's block-static counter (cosmetic; ours = .3).
- BUG FOUND, REPRODUCED: the fd computation `(int)(iob - _iob) |
  0x10000` compiles with the 990721 pointer-subtraction sequence
  (mult by 0x38E38E39) but NO mfhi -- the sra hits the unshifted
  byte difference, so the fd is idx*9 | 0x10000, not idx | 0x10000.
  With get_iob's fd<16 check the 1.0 layer supports only ~1 usable
  fd.  A genuine 990721 codegen bug shipped in 1.0; the TOOL vintage
  (16-byte IOBs, >> 4) shows how SCE later outgrew it.
- (void *) casts on function pointers in the table initialisers are
  NOT acceptable for parity: 2.9 changes the relocation form (symbol
  + addend 0 vs the ref's section-relative 0x10000000 placeholders).
  gcc 15 needs -Wno-incompatible-pointer-types instead (Makefile has
  a per-object rule).
- Remaining deltas to chase when convenient: get_dev's register
  assignment (a2/a3 permutation from some spelling detail) and
  sceOpen's dispatch store order (the ref keeps source order with
  the call-arg moves interleaved; our sched2 hoists sw zero to the
  block top).  Both are documented, not semantic.

## Binary reference points (version history)

- 1.0: DTL-S12000 (12 members) — THIS track.
- TOOL diag corpus (post-1.0, pre-2.4): libkernl-tool/ diag track;
  kprintf family nearly 1.0-identical, filestub = 1.0 core grown.
  (2026-08-21: TOOL's itof matches 1.0 but 2.0 rewrote itof — so the
  TOOL kprintf is pre-2.0; its 19-fn filestub is ahead of 2.0's 8-fn —
  the TOOL env is its own branch, not a linear release point.)
- 2.0: DTL-S12010 (17 members, Aug 2000 disc, clean) — Milestone 1.5.
  0/9 carryover members byte-identical; refs extracted on demand via
  ar p (script: ~/lib/ps2/compare-sdks.py).
- 2.4: /usr/local/sce_24 (22 members), 10 identical to 3.0.3.
  CAVEAT: mixed tree — 2.4.3 readmes + 2.5-era crt0.s/app.cmd.
- 3.0.3: /usr/local/sce (30 members).

## Milestone 1.5 findings: SDK 2.0 (recorded 2026-08-21)

Confirmed directly from the real disc (not just SDK-HISTORY.md's summary):
`ar t /u/aap/lib/ps2/DTL-S12010/sce/ee/lib/libkernl.a` lists exactly the
17 members above; every member's `e_flags` is `0x20924001` (noreorder,
5900, eabi64, mips3) — byte-identical to 1.0's, so 990721/991111 both
still apply, no new toolchain question.

### Member diff, 1.0 (12) -> 2.0 (17)

- **Gone**: `eestub.o`, `padstub.o` (the sim/pad *stub* backends).
- **Renamed + grown**: `eeloadelf.o` (1 fn: `sceSifLoadElf`, 2148B) ->
  `eeloadfile.o` (7 fns, 6548B/2196B text: `sceSifLoadElf`,
  `sceSifLoadElfPart`, `sceSifLoadModule`, `sceSifLoadModuleBuffer`,
  `sceSifLoadFileReset`, `sceSifGetIopAddr`, `sceSifSetIopAddr`, plus
  internal statics `_lf_bind`/`_lf_version`/`_sceSifLoadModule`/
  `_sceSifLoadElfPart`).  NOTE: 2.0's eeloadfile.o is the *small*
  version -- 2.4's (12-13 T syms, 9600B) additionally has
  `sceSifLoadStartModule(Buffer)`/`sceSifStopModule`/`UnloadModule`/
  `SearchModuleBy{Name,Address}`; not needed for the librw goal.
- **New**: `cache.o` (InvalidDCache/SyncDCache + i-variants),
  `intr.o` (Enable/DisableIntc/Dmac + i-variants + Set/ReleaseAlarm +
  i-variants -- pulled out of klib.o's raw syscall table into real
  functions), `thread.o` (InitThread, iWakeupThread,
  iRotateThreadReadyQueue), `tlbfunc.o` (TLB entry manipulation +
  ExpandScratchPad + SetDebugHandler), `tlbtrap.o` (kDebugException/
  kExitTLBHandler/kTLBException/xlaunch -- the TLB exception vectors),
  `iopreset.o` (sceSifRebootIop/ResetIop/SyncIop/IsAliveIop -- a
  rewrite, not a rename, of eestub's IOP-facing half), `iopinfo.o`
  (989B in the archive but a genuinely EMPTY compilation unit -- 0-byte
  .text/.data/.bss, only the two compiler marker symbols; `.mdebug`
  embeds the source filename `iopinfo.c`.  A placeholder member
  reserving the archive slot for later SDKs, not dead weight to chase;
  freesce doesn't need an empty member for this milestone at all).
- **Same name, 0/9 byte-identical** (full rebuild, not a recompile):
  `klib.o`, `glue.o`, `deci2.o`, `tty.o`, `kprintf.o`, `sifcmd.o`,
  `sifrpc.o`, `filestub.o`, `iopheap.o`.  `filestub.o` grows to an
  8-fn `sce*` family (`sceOpen`/`sceClose`/`sceRead`/`sceWrite`/
  `sceLseek`/`sceIoctl`/`sceFsInit`/`sceFsReset` -- 1.0's `fs_*` core
  renamed, with the `eestub.o` `sce*` stubs now real implementations).

CAVEAT for klib.o specifically (matters only for a FULL Milestone 1.5,
not the eeloadfile.o-only step): 2.0's klib.o **drops**
InitMainThread/InitHeap/InitSys/EnableInt/DIntr/EIntr from its raw
syscall table entirely.  2.0's crt0 (v1.10, SDK-HISTORY.md) calls
syscalls 60/61 directly from asm instead of through libkernl wrapper
functions, and thread.o picks up InitThread/iWakeupThread/
iRotateThreadReadyQueue.  A real ABI-shape change, irrelevant to
freesce's own crt0 (which stays 1.0-vintage either way) but a blocker
if this milestone ever tries to byte-match 2.0's own crt0.s too.

### eeloadfile.o: what sceSifLoadModule actually does

Disassembled directly (no source shipped for this member in any globe
branch -- library sources only start appearing at 2.0 for OLD/sdr/vu0,
per SDK-HISTORY.md's shipping timeline).  `sceSifLoadModule` itself is
trivial -- 5 instructions, pure forwarder:

    sceSifLoadModule(path, arg_len, args):
        return _sceSifLoadModule(path, arg_len, args, 0);

`_sceSifLoadModule` (the real ~200-instruction body) does:
1. `_lf_bind()` -- binds the IOP `loadfile.irx` SIF server once (a
   `-1`-sentinel static, same idiom as eeloadelf.c's `_le_bind`).  Bind
   failure returns whatever `_lf_bind` itself returned.
2. `_lf_version()` -- version-checks the bound server; mismatch returns
   a hardcoded `0xfffefffc` = **-0x10004**.  This is exactly
   `SCE_EVERSIONMISS` (already `#define`d in freesce's own sifdev.h as
   `0x10004`, from an earlier session, before this disassembly existed
   -- another case of freesce's header work anticipating the binary
   correctly, same pattern as sifrpc.h's `tid` field).  Matches the 2.0
   readme's documented "sceOpen() version check against loadfile.irx"
   behavior noted in SDK-HISTORY.md.
3. `strncpy`s `path` into a 252-byte bss request buffer (capped, NUL
   forced at the end -- same shape as eeloadelf.c's 256-byte `_le_data`
   path field).
4. Copies the caller's `args` (up to 252 bytes) into the request packet
   right after the path, via a hand-unrolled alignment-aware copy loop
   (`ldl`/`ldr`/`sdl`/`sdr` for the unaligned case, `ld`/`sd` for the
   aligned one, `lwl`/`lwr`/`swl`/`swr` for the final <8-byte tail) --
   the same idiom already seen reconstructing sifrpc.o/sifcmd.o, not a
   new pattern to learn.
5. One `sceSifCallRpc(client, fno=4, size=512, ...)` to the IOP
   loadfile server; propagates its status back (another hardcoded
   negative on early-`bgezl` failure).

No new external dependencies: `sceSifBindRpc`/`sceSifCallRpc` (already
in freesce's sifrpc.c) and `memcmp`/`memcpy`/`memset`/`strncpy` (libc)
are the entire U-set.  Comparable in scope to one sifcmd.o-class
function, not a stub -- budget accordingly, but it's genuinely the
minimal correct unit of work (one small member, no ripple into any
other member).

**CORRECTED (landing session, 2026-08-21): there IS one more external
dependency**, missed by this preliminary summary before the object was
fully disassembled -- `__ps2_klibinfo__`, a real DTL-S12010 klib.o
export (16 bytes, "PsIIlibkernl2000") that `_lf_version()` reads
(bytes 12..15, the version digits) to compare against the IOP
loadfile.irx server's cached version reply.  See "RESULTS" below for
how this was resolved without touching the already-landed 1.0 klib.c.

### Header readiness

`ee/include/sifdev.h` already declares `sceSifLoadModule`/
`LoadModuleBuffer`/`LoadStartModule(Buffer)`/`LoadElf`/`LoadElfPart`/
`StopModule`/`UnloadModule`/`SearchModuleBy{Name,Address}`/
`LoadFileReset` and `SCE_EVERSIONMISS` -- written in an earlier
session, ahead of this disassembly.  Gap: `sceSifGetIopAddr`/
`sceSifSetIopAddr` are NOT yet declared anywhere in the tree; add them
when reconstructing eeloadfile.o.

### Recommended scope

1. **Minimal / librw-unblocking**: reconstruct `eeloadfile.o` (7 fns)
   against DTL-S12010's real object, replacing `eeloadelf.c`.  One TU,
   same "exactly SCE's layout" policy as every other member.  Nothing
   else in KERNLFUNCS needs to change.
2. **Full Milestone 1.5** (later, optional): rebuild the other 8
   carryover members plus the 6 new ones, matching 2.0's shapes.  Only
   worth doing if byte-parity against 2.0 specifically (not just
   "linkable with 2.0-era code") becomes a goal in its own right.

## Milestone 1.5 eeloadfile.o RESULTS (landed 2026-08-21)

`eeloadfile.o` LANDED: `ee/src/lib/kernl/eeloadfile.c`, built against
the DTL-S12010 reference (`/u/aap/fun/toolps2/libdev-ref/kernl20/
eeloadfile.o`, extracted via `ar p`).  `.data`/`.rodata`/`.bss` all
byte-exact (4B/4B/556B).  2/11 functions fully EXACT
(`sceSifLoadFileReset`, `sceSifGetIopAddr`); 3 more (`sceSifLoadModule`,
`sceSifLoadElfPart`, `sceSifLoadElf` -- the one-line forwarders) differ
from the reference *only* in their `jal` target's address, an
inevitable consequence of the file's other functions carrying
residuals and shifting layout, not a real content difference.  The
remaining 6 (`_lf_bind`, `_lf_version`, `sceSifLoadModuleBuffer`,
`_sceSifLoadModule`, `_sceSifLoadElfPart`, `sceSifSetIopAddr`) carry
the same accepted register-allocation/scheduling-residual class
documented throughout [[freesce-re-method]] (most at the reference's
*exact* instruction count; the two `memcpy`/args-copy functions run
4-6 instructions short, traced to gcc emitting a genuine `nop` delay-
slot filler in the reference's inlined 252-byte copy loops where ours
fills the slot with the next pointer increment -- gcc's own memcpy-by-
constant-size lowering choice, not a source-level lever).  Builds
clean (zero warnings) on both the parity compiler (990721) and
freesce's own installed toolchain, plus a direct `-Wall` compile under
ps2dev's gcc 15.  `make kernl-check` and `make libs` both pass with no
new undefined symbols and no regressions in any other member.

Findings that corrected or sharpened the preliminary disassembly notes
above:

- **`_lf_bind` does more than bind.** On a *fresh* successful bind
  (not the fast-path re-entry) it also issues a one-shot
  `sceSifCallRpc(&cd, 0xff, ...)` -- fno `0xff`, no request payload,
  4-byte reply -- and caches the reply in `_lfversion`.  `_lf_version()`
  then just `memcmp()`s that cached value against
  `__ps2_klibinfo__+12` on every call.  The preliminary summary's
  "binds+version-checks" phrasing was correct in outline but the
  version-fetch RPC (and its own distinct failure return,
  `-SCE_ECALLMISS`, vs plain `-1` for an outright bind failure) wasn't
  visible before this pass.
- **The 512B request buffer's fno=0 for the public `sceSifLoadModule`,
  not fno=4.** `_sceSifLoadModule`'s 4th parameter is passed straight
  through as `sceSifCallRpc`'s fno, and the public wrapper always
  passes 0.  The preliminary "fno=4" note (written from a first pass
  over the disassembly) doesn't match; corrected here since a future
  full Milestone 1.5 pass (rebuilding filestub.o's `sce*` family etc.)
  will want the right fno family for the loadfile IOP server, not a
  guess.
- **`__ps2_klibinfo__` is a real, missed external dependency** (see
  above).  Resolved with a new file, `ee/src/lib/kernl/klibinfo20.c`
  (added to `KERNLFUNCS`), holding just this one symbol -- not folded
  into klib.c, to keep that already-landed 1.0-vintage member's own
  byte-parity bookkeeping (127/130 at the time) undisturbed.  Move it
  into klib.c (and delete the shim) if/when a full 2.0 klib rebuild
  happens.  (klib.c's own count later became 125/128 when cache.o
  landed and took SyncDCache/iSyncDCache with it -- see "Milestone 1.5
  cache.o RESULTS" below.)
- **1.0's `eeloadelf.c` is retired** (`git rm`, recoverable from
  history) now that `eeloadfile.c` covers `sceSifLoadElf` via the
  shared `_sceSifLoadElfPart` helper.  `KERNLFUNCS` and `kernl-check`
  updated accordingly; a `PARITYREF20` var (pointing at
  `libdev-ref/kernl20/`) was added alongside the existing 1.0
  `PARITYREF` since this one member's reference comes from a different
  disc.
- **`sceSifLoadElfPart`'s `data->sp`/`data->dummy` fields are left
  untouched by the RPC path** -- only `epc` and `gp` get written from
  the 16-byte reply's first two words.  Confirmed directly from the
  object (only two stores to `*data`, nothing touches offsets 8/12);
  reproduced as-is rather than "fixed", per this tree's standing policy
  of matching observed SCE behaviour over assumed intent.

## Milestone 1.5 cache.o RESULTS (landed 2026-08-21)

Second 2.0 member picked off the same session as eeloadfile.o, chosen
for being the smallest brand-new (not carryover) member: 6 functions,
`.text` only (no `.data`/`.rodata`/`.bss`), and **zero external
relocations** -- confirmed from the reference's `.rel.text`: the only
two targets are its own `_sceSDC`/`_sceIDC`.  No SIF/RPC/libc
dependency at all, unlike eeloadfile.o.

`ee/src/lib/kernl/cache.c`.  Four public entry points (`SyncDCache`,
`iSyncDCache`, `InvalidDCache`, `iInvalidDCache`) share one static
two-way D-cache walk (`_sceSDC` for sync/writeback, `_sceIDC` for
invalidate): for each of 64 index slots * 2 ways, `cache 0x10,<way>`
(Index Load Tag) loads the line's tag, `TagLo & 0xfffff000` plus the
index reconstructs the physical address that line currently caches,
and if it falls in the caller's `[lo,hi]` range, `cache 0x14,<way>`
(writeback) or `cache 0x16,<way>` (invalidate) acts on just that line
-- never a full cache flush.  `SyncDCache`/`InvalidDCache` additionally
bracket the walk with a DIntr/EIntr-*shaped* critical section that is
fully inlined rather than a call to `DIntr()`/`EIntr()` (consistent
with the zero-relocation finding above), and round the caller's
`[start,end)` down to 64-byte (one cache line) boundaries first.  The
i-variants skip the critical section (already atomic in interrupt
context) and tail-call straight into the walk (`j`, not `jal` -- no
stack frame, matching the reference).

Result: `_sceSDC` and `iSyncDCache` **EXACT**; `_sceIDC` differs from
the reference only in branch-target address text (a cosmetic
disassembly artifact of the function sitting at a different absolute
offset in the two objects -- every instruction word is bit-identical,
same class as eeloadfile.o's `jal`-target false positives) and
`iInvalidDCache` likewise (its one `j`'s target address text differs,
encoding identical); `SyncDCache`/`InvalidDCache` carry a small, real
register-allocation residual (reference writes the initial `mfc0
$s0,$12` result straight into the callee-saved `$s0` it needs to
survive the call; our code routes it through `$v1` first) -- tried
bundling the read+mask into one atomic asm block (see below), which
fixed an analogous case for the tag read but made *this* one worse (28
ins instead of 30, extra reshuffling), so reverted and accepted as a
documented residual after the honest attempt, per this tree's usual
bar.  Net: 2/6 functions fully EXACT, the other 4 either cosmetic-only
or a small accepted residual -- comparable in quality to eeloadfile.o's
landing.

Findings:
- **A genuine COP0-read scheduling hazard, and how to avoid it.**
  Reading `TagLo` (`mfc0 %0,$28`) immediately followed by a dependent
  use (`and`) in separate C statements makes gcc insert a spurious
  extra `nop` the reference does not have, *unless* something
  independent is available to fill the gap (which is exactly what
  happens for the *other* mfc0 in this file, `Status`/$12, where the
  next statement is unrelated and naturally fills the slot -- so the
  hazard is real, not a `_fs_taglo`-specific artifact).  Fixed by
  bundling the read and the mask into one `.set noreorder` /
  `.set reorder`-wrapped asm block (`_fs_tagaddr()`), which took
  `_sceSDC`/`_sceIDC` from 42/40 and 42/40 instructions to a fully
  EXACT 40/40 and a cosmetic-only 40/40.  The same bundling trick made
  `SyncDCache`'s analogous `Status` read *worse* (see above) -- it is a
  targeted fix for a specific observed gap, not a general-purpose one
  to reach for by default.
- **A per-address-iteration trailing `sync` easy to miss.**  Each of
  the loop's 64 iterations ends with one more unconditional `sync`
  after both ways' conditional writeback/invalidate blocks, before the
  index increments by 64 -- distinct from the `sync` that opens each
  way's tag load.  Missing it didn't change the instruction count
  dramatically but did turn two plain `bnez`+`nop` branch pairs into
  `bnezl` with the loop increment hoisted into the (now-conditional)
  delay slot, since without a real trailing instruction to fall
  through to, gcc's scheduler found it profitable to speculate the
  increment past both branches -- a good example of a *missing*
  instruction manifesting as *extra*, differently-shaped code
  elsewhere, not just a same-shape gap.
- **`SyncDCache`/`InvalidDCache` needed a `FREESCE_SKY_STUBS` branch
  that the initial reconstruction didn't have.**  The inlined
  DIntr/EIntr-shaped bracket issues a real `ei` on the taken path,
  which `EnableInt.c` already documents as unsafe on the SKY
  simulator (spurious interrupt into the fake monitor ROM, observed to
  re-run `main()`).  Added SKY-stub bodies for all four public
  functions (no-ops, matching `2.4-forward/SyncDCache.c`'s older
  "flush everything or nothing" simplification's spirit but now
  correctly scoped to SKY only, since hardware gets the real per-line
  walk) and guarded the real implementation and its two static helpers
  under `#else`, avoiding an unused-static warning on the SKY build.
- **Superseded, not merely added to, klib.c.**  1.0's klib.o already
  has `SyncDCache`/`iSyncDCache` as plain raw-syscall slots (101/-105)
  -- real logic and `InvalidDCache`/`iInvalidDCache` don't exist until
  2.0's cache.o.  Landing cache.o as an *additional* KERNLFUNCS member
  would have collided on those two names, so klib.c's two syscall-slot
  bodies (both branches: SKY no-op and hardware `_fs_sc2`) were
  deleted and its header comment/count updated (130 names shipped from
  klib.c -> 128; the "13 names have a 2.4-forward sibling" list -> 7,
  since SyncDCache/iSyncDCache moved from "later-SDK sibling parked
  elsewhere" to "actually shipped, from cache.c" instead).  This is the
  same shape of change as eeloadfile.o replacing eeloadelf.c, just at
  symbol grain instead of whole-file grain.
- **The old `2.4-forward/SyncDCache.c`/`iSyncDCache.c` simplification
  is now superseded by real knowledge, not just deferred.**  Those two
  files deliberately flushed the *whole* D-cache via `FlushCache(0)`
  instead of walking the range, with a comment explaining the two-way
  walk "is not worth guessing at" without a reference object.  This
  session had the real DTL-S12010 object in hand, so cache.c
  implements the actual walk instead of carrying the simplification
  forward -- those two 2.4-forward files are now purely historical
  (their SDK vintage was never confirmed as 2.0 specifically, unlike
  everything landed this session, which is byte-diffed against
  DTL-S12010 directly).

`make libs` builds `libkernl.a` and `libkernl_sky.a` clean, `cache.o`
resolving to exactly one definition of each of its four public names
(checked with `ee-nm`, no duplicate with klib.o).  Zero warnings on
all three toolchains (990721 parity compiler, freesce's own installed
ee-gcc, ps2dev's `mips64r5900el-ps2-elf-gcc` 15.2.0 with `-Wall`, both
hardware and `-DFREESCE_SKY_STUBS` builds of cache.c).

## Milestone 1.5 iopheap.o RESULTS (landed 2026-08-21)

Third 2.0 member landed this session, and the first *carryover*
member (same name at both vintages, unlike eeloadfile.o's rename or
cache.o's brand-new status) -- picked because at 3488B (1.0) / 3248B
(2.0) it's the smallest of the 9 carryover members needing a genuine
2.0-shaped rebuild, and because its 1.0 source (already landed,
`ee/src/lib/kernl/iopheap.c`) was a solid, well-understood starting
point to diff forward from rather than a from-scratch disassembly.

Same four entry points (`sceSifInitIopHeap`, `sceSifAllocIopHeap`,
`sceSifFreeIopHeap`, `sceSifLoadIopHeap`), same `SifClient`/RPC layout
and fnos (1/2/3), but three real behaviour changes confirmed directly
from the object (not guessed):

1. **All four `printf` debug lines are gone.**  2.0's object has zero
   relocations to `printf` and correspondingly no `.rodata` section at
   all (1.0's 74-byte `.rodata` held only those four format strings).
2. **`sceSifInitIopHeap` now returns `int`** (0 success, -1 if the
   bind RPC call itself fails) instead of 1.0's `void`, and no longer
   hangs forever on that failure -- 1.0's `printf("bind errr");
   for(;;);` is simply gone.  freesce's own `sifdev.h` already declared
   this function `int`, written in an earlier session ahead of this
   disassembly -- another case (see eeloadfile.o's `SCE_EVERSIONMISS`)
   of the header work anticipating the binary correctly.  Also: 1.0
   short-circuits a repeat call via `if (_bind >= 0) goto l_exit`; 2.0
   has no such fast path at all and unconditionally re-attempts the
   bind on every call (confirmed from the object: execution always
   falls straight through to the bind attempt, never tests `_bind` on
   entry -- only the *retry-after-`cd.server==0`* spin reuses the
   existing `_bind`-style flag, and only to gate the OTHER three
   functions, not to skip re-binding in this one).
3. **`sceSifFreeIopHeap`/`sceSifLoadIopHeap` gained the `_bind < 0`
   guard `sceSifAllocIopHeap` already had at 1.0** (return 0/nothing
   immediately if never successfully bound, instead of blindly issuing
   the RPC).  `sceSifLoadIopHeap`'s path-copy cap also dropped from
   1.0's 256 to 252 (truncation sentinel 255 -> 251) to keep a 256-byte
   total dest+path request buffer -- 2.0's `_lih_data` is 256B (4+252)
   where 1.0's was 260B (4+256), confirmed from `.bss` layout.

Result: `sceSifFreeIopHeap` **EXACT**; `sceSifAllocIopHeap` differs
from the reference only in branch-target address text (cosmetic, same
false-positive class as eeloadfile.o's/cache.o's); `sceSifInitIopHeap`
and `sceSifLoadIopHeap` carry accepted residuals, comparable to or
better than their own 1.0 predecessors' residuals at landing (1.0's
Init was 0.96, Load 0.53; 2.0's Init improved from 0.30 to 0.74 across
two attempts below, Load sits at 0.62). `.data`/`.bss` both EXACT
(4B / 512B); no `.rodata` on either side, matching the reference.

Findings:
- **`.bss` layout requires `_fih_data` and `_lih_data` to gain
  `__attribute__((aligned(64)))`, which 1.0's versions of both arrays
  did NOT have.**  1.0 packs `_fih_data`/`_lih_data` back-to-back with
  no gap (`.bss` symbol table: `_aih_data`@0x80, `_fih_data`@0x90,
  `_lih_data`@0xa0 -- exactly 16B apart, natural 4-byte packing).  2.0
  leaves a 48-byte gap before each (`_aih_data`@0x80, `_fih_data`@0xc0,
  `_lih_data`@0x100 -- each landing on the next 64-byte boundary),
  which only happens if both arrays carry the alignment attribute
  themselves; confirmed by test-compiling with and without it and
  comparing the resulting symbol offsets, not inferred from the gap
  alone.  Total `.bss` went from 1.0's 420B (0x1a4) to 2.0's 512B
  (0x200) purely from this new padding plus the smaller `_lih_data`
  (256B instead of 260B) -- the object shrank in the small print
  (individual function sizes) but grew in `.bss` overall.
- **A single call site reused via backward `goto`, not a duplicated
  call, is required to get the retry loop's register allocation
  right -- and matters even when both C shapes are semantically
  identical.**  First attempt wrote the retry as a `while` loop that
  called `sceSifBindRpc` from two textually-separate call sites (once
  before the loop, once inside it); gcc compiled that as two literal
  `jal` instructions, doubling `sceSifInitIopHeap` to 46 instructions
  (ratio 0.34) against the reference's single-call-site 30. Rewriting
  to match 1.0's own already-verified idiom exactly -- `goto l_bind;
  l_delay: {spin}; l_bind: r = sceSifBindRpc(...); ...; if
  (cd.server==0) goto l_delay;` -- dropped it to 32 instructions
  (ratio 0.74) by letting the compiler reuse one call site and (as a
  side effect) correctly hoist the struct's base address into a
  *second* callee-saved register (matching the reference's own
  two-register frame) instead of fully constant-folding the address
  into one register the way the `while`-loop version did. The
  remaining 2-instruction gap is in the delay-spin loop's exact
  branch-delay-slot shape and was accepted as a residual after this
  fix, rather than chased further.
- **`sceSifLoadIopHeap`'s copy loop is *shorter* than the reference,
  not longer** -- the opposite of the usual residual shape in this
  tree.  The reference recomputes the destination buffer's address
  (`_lih_data`'s base + the loop index) from scratch on every
  iteration (`addiu $v1,$a3,256` reappearing inside the loop body);
  our rebuild's compiler instead hoists that into a single running
  pointer incremented once per iteration -- a genuine strength-
  reduction optimization the reference plainly didn't get for this
  specific loop, even though 1.0's *own* reference (same compiler,
  same general shape) already does the hoist-once-and-increment thing
  for its equivalent loop. Read as-is (functionally identical, just
  8 fewer instructions) and accepted as a residual rather than an
  error to chase, since the source shape is unchanged from 1.0's
  already-accepted equivalent.

`make libs` builds `libkernl.a`/`libkernl_sky.a` clean, `iopheap.o`
compiling and linking into both archives with no new warnings beyond
the pre-existing (and pre-1.0-landing) 990721-specific "requested
alignment ... greater than implemented alignment of 16" notice on the
`aligned(64)` arrays -- confirmed benign and unchanged in kind from
what 1.0's own `iopheap.c` already triggered for `rdata`/`_aih_data`;
freesce's own installed `ee-gcc` and ps2dev's `mips64r5900el-ps2-elf-
gcc` 15.2.0 with `-Wall` both show zero warnings. `Makefile`'s
`kernl-check` line for iopheap.o repointed from `PARITYREF` (1.0) to
`PARITYREF20` (2.0). No SKY-specific branch needed (the file never
touches raw `ei`/`di`/cache instructions directly, same as 1.0's).

## Milestone 1.5 deci2.o RESULTS (landed 2026-08-21)

Fourth 2.0 member landed this session, and the second carryover
rebuild -- picked right after iopheap.o because the raw size diff
(1.0: 3212B, 2.0: 3328B) already hinted at a small, surgical change:
9 of the 10 functions (`sceDeci2Close/ReqSend/Poll/ExRecv/ExSend/
ExReqSend/ExLock/ExUnLock`, `kputs`) are byte-identical in size (and,
it turned out, in every instruction) between the two vintages. Only
`sceDeci2Open` grew, from 48B to 68B (+5 instructions), and the
object gained a `.bss` section (36B, none in 1.0) it didn't have.

The change: 1.0's `sceDeci2Open` args[] is a 4-word stack array with
only 3 words ever written (protocol, opt, handler) -- issues.txt #16
already found and documented that 1.0 passes stack garbage as the 4th
word, since there's no `.bss`/`.data` in 1.0's object to point a real
work area at. 2.0 fixes exactly that gap: it allocates a real 36-byte
`.bss` buffer (the object's own symbol table names it `userarea`) and
writes `(int)&userarea | 0x20000000` into `args[3]` before the call.
`0x20000000` is `SCE_NOWBDC` ("not write back d-cache") -- already
defined in `sifdev.h` from an earlier session but unused until now;
OR'd into an EE KSEG0 address (0x80xxxxxx) it produces the KSEG1
(uncached) equivalent (0xA0xxxxxx), the usual PS2 idiom for handing a
buffer to a hardware/IOP-facing manager without cache-coherency
concerns.

Result: **10/10 functions EXACT**, `.bss` EXACT (36B) -- full 100%
byte-parity on the first attempt, no residuals at all, matching 1.0's
own 100% landing quality for this member. Zero warnings on all three
toolchains (990721 parity compiler, freesce's own installed ee-gcc,
ps2dev's `mips64r5900el-ps2-elf-gcc` 15.2.0 with `-Wall`, both
hardware and `-DFREESCE_SKY_STUBS` builds).

`make libs` builds `libkernl.a`/`libkernl_sky.a` clean, `deci2.o`/
`userarea` each resolving to exactly one definition (checked with
`ee-nm`). `Makefile`'s `kernl-check` line repointed from `PARITYREF`
(1.0) to `PARITYREF20` (2.0). `userarea` is declared inside the
`#else` (hardware) branch only, alongside the existing
`#ifdef FREESCE_SKY_STUBS` split this file already had (SKY fails
every `sceDeci2Open` with `DECI2_ERR_NOROUTE` rather than attempting a
real DECI2 manager call, unchanged from 1.0) -- keeps the SKY build
free of an unused-static warning.

## Milestone 1.5 tty.o RESULTS (landed 2026-08-21)

Fifth 2.0 member landed this session, and the third carryover rebuild
-- diffed forward from the already-landed 1.0 `tty.c`. Only 4 of the
7 functions changed size at all (`sceTtyHandler` +6 instructions,
`sceTtyWrite` +8, `sceTtyRead` +2, `sceTtyInit` unchanged); the three
`Queue*` helpers stayed byte-identical.

The one clear behavioural change, found in `sceTtyWrite`: 1.0 disables
interrupts with a bare, unconditional `di` (no `diei.o`/DIntr yet at
1.0 -- see issues.txt #15). 2.0 instead spins `di; sync.p; mfc0
$v0,$12; and $v0,$v0,mask; retry if still set` -- the exact same
DIntr-shaped verified-disable idiom this session already landed
inlined in cache.c's `SyncDCache`/`InvalidDCache` (confirmed: 2.0's
tty.o has no new relocation to `DIntr`, so this is inlined here too,
not a call). `sceTtyWrite`'s `ei` at the end stays a bare, unverified
instruction, same asymmetry DIntr.c/EIntr.c already document (only
the disable side races).

sceTtyRead and sceTtyHandler also changed size, but no additional
*behavioural* difference was found in either -- both instruction-count
deltas trace to the same kind of register-allocation/scheduling shape
difference already accepted for these two functions at 1.0's own
landing (neither was byte-exact even there). One consistent pattern
worth naming: 2.0 does not hoist the `'\n'`/`'\r'` character constants
into persistent registers the way 1.0's reference does (fresh `li`
loads at each comparison instead) in both `sceTtyRead` and
`sceTtyWrite` -- plausibly a knock-on effect of the extra register
pressure `sceTtyWrite`'s new verify-loop introduces, not a source
change; the C source for both comparisons is unchanged from 1.0's.

Result: 3/7 functions EXACT (`QueueInit`, `QueuePeekWriteDone`,
`QueuePeekReadDone` -- unchanged from 1.0's own count for this file).
`sceTtyHandler`/`sceTtyWrite`/`sceTtyRead`/`sceTtyInit` all carry
register-allocation/scheduling residuals in the same accepted class
1.0's landing already established for this member, with instruction
counts close to the reference throughout (98/102, 78/84, 51/48,
48/47). `.rodata`/`.bss` both EXACT. Not chased further than this,
consistent with how much rework 1.0's own version of this file
already needed to reach its accepted bar.

`make libs` builds `libkernl.a`/`libkernl_sky.a` clean, zero warnings
on all three toolchains (990721 parity compiler, freesce's own
installed ee-gcc, ps2dev's `mips64r5900el-ps2-elf-gcc` 15.2.0 with
`-Wall`), both hardware and `-DFREESCE_SKY_STUBS` builds. `Makefile`'s
`kernl-check` line repointed from `PARITYREF` (1.0) to `PARITYREF20`
(2.0).

## Milestone 1.5 glue.o RESULTS (landed 2026-08-21)

Sixth 2.0 member landed this session, and the fourth carryover rebuild
-- diffed forward from the already-landed 1.0 `glue.c`. Four functions
changed shape (`VSync` shrank 92B->64B, `sbrk` grew 112B->168B); the
1.0-only `VSyncSleepThread` (16B) disappeared entirely; `VSync2` (96B)
is new. The other 13 functions (`write`/`read`/`open`/`close`/`ioctl`/
`lseek`/`isatty`/`fstat`/`getpid`/`kill`/`stat`/`unlink`/`putnum`/
`get_mem_info` -- 14 names, one more than "13" since `write` lands
cosmetic-only rather than fully exact, see below) are unchanged.

Three real behavioural changes, confirmed from the object:

1. **`VSyncSleepThread` and its syscall-31 fast path are gone.** 1.0's
   `VSync` checked a `.data` flag (`vsyncsleepthread`) set by a
   separate exported function and, if set, took a completely different
   syscall-based path instead of polling `INTC_STAT`. 2.0's `VSync`
   doesn't export `VSyncSleepThread` at all and is back to a plain,
   unconditional busy-poll -- confirmed by the symbol table (no
   `VSyncSleepThread` among 2.0's exports) and by `.data` shrinking
   from 3 words (`ttyinit`/`vsyncsleepthread`/`heap_ptr`) to 2
   (`ttyinit`/`heap_ptr`).
2. **`VSync2` moves into glue.o, and it is NOT what the tree's own
   pre-existing `VSync2.c` said it was.** That file (moved to
   `2.4-forward/` this session, its own header now says why) wraps the
   `INTC_STAT` writes in `DIntr()`/`EIntr()`, zeroes both `flag0` and
   `flag1` before calling `SetVSyncFlag`, and returns a hardcoded 0.
   2.0's real object does none of that: no `DIntr`/`EIntr` calls at
   all (confirmed: no such relocations), only `flag0` gets zeroed
   before the call (`flag1` is passed uninitialized), and the function
   returns `flag1` itself -- an `int64_t`, read back via a single 8-byte
   `ld` from the stack, so its upper 32 bits are whatever garbage was
   already there (only the lower 32 ever get written, through an
   `int *` cast). Reproduced as found, matching this tree's standing
   policy of observed-over-assumed behaviour.
3. **`sbrk` gained the same verified-interrupt-disable bracket this
   session already landed in cache.c/tty.c**, replacing 1.0's bare
   unconditional `di`/`ei`, and now queries `EndOfHeap()` (freesce
   already has this as its own member) instead of `SetHeap(1, 0)`.
   One real asymmetry, reproduced as observed rather than "fixed": the
   success path's `ei` is correctly conditional on whether this call
   actually disabled interrupts, but the `ENOMEM` failure path's `ei`
   stays unconditional -- SCE updated one exit path to the new pattern
   and not the other.

Result: 13/17 functions land EXACT or cosmetic-only (`write` differs
from the reference only in a branch-target address, the same
false-positive class as eeloadfile.o's `jal`-target diffs). `VSync`
(16/13 ins), `VSync2` (26/24 ins) and `sbrk` (44/42 ins) carry small
accepted register-allocation/address-materialization residuals: the
reference computes the fixed `INTC_STAT` address (`0x1000f000`) via a
cheaper `lui`+negative-offset-load encoding that this build's `lui`+
`ori`+load encoding doesn't reach for the same source (tried removing
`VSync`'s explicit `return` to match 1.0's original "falls off the
end" idiom -- shaved 2 instructions but introduced a `-Wreturn-type`
warning under `-Wall` that this tree's zero-warnings bar doesn't
allow, so kept the explicit return); `sbrk`'s gap is `incr` not
folding into the `EndOfHeap()` call's delay slot the way the
reference's does (tried reordering the `old`/`limit`/`new` statements,
which closed 4 of the 6 instructions of gap, and swapping the add's
operand order, which didn't help further -- accepted after these two
honest attempts, consistent with this tree's usual bar).

`.data` EXACT (8B, `ttyinit`+`heap_ptr` only). `make libs` builds
`libkernl.a`/`libkernl_sky.a` clean; `VSync`/`VSync2`/`SetVSyncFlag`/
`EndOfHeap` each resolve to exactly one definition (checked with
`ee-nm`). Removing `VSync2` from `KERNLFUNCS` (it now lives inside
`glue.c`, not its own member) exposed a real, previously-latent
Makefile bug: `$(AR) r` only adds/replaces the members it's given, it
never *removes* a member that dropped out of `KERNLOBJS`/
`KERNLSKYOBJS` between builds -- the archive kept a stale `VSync2.o`
from the previous build, producing a duplicate-symbol archive nothing
in this tree had ever exercised before (every prior KERNLFUNCS change
this whole project only ever *added* members). Fixed with `rm -f $@`
before each `$(AR) r` in the `libkernl.a`/`libkernl_sky.a` rules, so a
future member removal can't silently leave a stale duplicate behind.
Zero warnings on all three toolchains, both hardware and
`-DFREESCE_SKY_STUBS` builds. `Makefile`'s `kernl-check` line
repointed from `PARITYREF` (1.0) to `PARITYREF20` (2.0).

## Milestone 1.5 filestub.o RESULTS (landed 2026-08-21)

Seventh 2.0 member landed this session, and by far the biggest single
landing since eeloadfile.o's original reconstruction: unlike every
other carryover this session (a diff against the already-landed 1.0
source), filestub.o's 2.0 shape required disassembling all 12
functions close to from scratch, because the member's whole
*architecture* changed, not just individual functions.

**What changed, structurally:**

- 1.0 split the file-I/O role across two members: `eestub.o` (the
  public `sce*` front end, a device table dispatching to per-backend
  function pointers -- "sim"/`fs_*`, "pads"/"pad"/`pad_*`, ""/
  `_nodev`) and `filestub.o` (just the `fs_*` RPC backend, 9 static-
  ish functions). 2.0 collapses this entirely: the device table,
  `get_dev`, `_nodev`/`_nulldev` are all gone; `sceOpen`/`sceClose`/
  `sceRead`/`sceWrite`/`sceLseek`/`sceIoctl` talk straight to the
  host file server (bind id `0x80000001`, same as 1.0's "sim" slot)
  with a **hardcoded fno per operation** (open=0, close=1, read=2,
  write=3, lseek=4) instead of a per-device-table fno field. `pad`/
  `pads` access has no replacement at 2.0 in this member at all --
  matches the plan's pre-existing "padstub.o: GONE at 2.0, no
  replacement identified" entry, now confirmed directly from the
  object rather than inferred.
- `struct Iob` shrinks from 1.0's 36 bytes to 16. Of that, only two
  fields are ever touched by any function reversed here: the host fd
  (offset 0) and the flag word (offset 4) -- the trailing 8 bytes are
  never read or written, kept as `reserved` rather than assumed dead.
  `sceOpen`'s return value simplifies too: a plain 0..15 index, not
  1.0's `index | 0x10000`.
- Every RPC-issuing entry point now shares ONE big scratch buffer
  (`_send_data`, sized for `sceOpen`'s masked-flag-plus-1024-byte-path
  request, the largest use) and one small `aligned(64)` reply buffer
  (`_rcv_data`) -- the same "one shared buffer per member" idiom
  eeloadfile.o already established at 2.0, replacing 1.0's five
  separate named arrays (`_open_data`/`_close_data`/`_lseek_data`/
  `_read_data`/`_write_data`). No more per-operation `pos` field is
  sent either: `sceLseek` always goes over RPC now (no local
  SEEK_SET/SEEK_CUR arithmetic the way 1.0's `eestub.c` sceLseek did),
  and `sceRead`/`sceWrite` don't transmit a file position at all --
  the host apparently tracks it now.
- `sceFsInit` does a version handshake identical in shape to
  eeloadfile.o's `_lf_bind`: bind to `0x80000001`, then a one-shot
  `fno=0xff` RPC whose 4-byte reply is cached (`_fsversion`) and later
  compared (`_fs_version`) against `__ps2_klibinfo__+12` on every
  `sceOpen` call. It also does the *whole* 16-entry `Iob` zeroing pass
  that 1.0's `new_iob()` did lazily on its first call -- moved here,
  once, at init time -- and a defensive `sceSifWriteBackDCache` flush
  of the read-intr reply area before any real I/O happens.
- `errno` is untouched anywhere in this member (confirmed: no
  relocation to it at all) -- every entry point returns its error
  code directly (`-SCE_EBADF`, `-SCE_ENODEV`, `-SCE_EVERSIONMISS`,
  `-SCE_ECALLMISS`, all already-defined `sifdev.h` constants whose
  *numeric values* matched exactly once decoded from raw hex,
  confirming the constants and not just guessing at names) instead of
  1.0's "set the global `errno`, return -1".
- `new_iob` brackets its scan with the same verified-disable bracket
  (`di; sync.p; retry until Status.EIE clears`, then unconditional
  `ei`) already landed this session in cache.c/tty.c/glue.c, replacing
  1.0's `eestub.c` doing the di/ei *around* the call site instead of
  inside the allocator itself.
- `sceIoctl`'s `cmd != 1` path returns 0 if `iob->flag & 0x8000` is
  set, otherwise the *stale* `_rcv_data[0]` left over from whatever
  RPC this `iob` last issued -- reproduced as observed; 1.0's
  `fs_ioctl` only ever handled `cmd == 1` and returned 0 for
  everything else, so this is new (if slightly obscure) territory,
  not a continuation of a documented 1.0 behaviour.
- `sceLseek`/`sceRead`/`sceWrite` share a "if `iob->flag & 0x8000` is
  set, return that value directly instead of the RPC reply" early-
  return that 1.0 has no equivalent of; `sceClose` does not have this
  check (its success path always clears `flag` and returns the RPC
  reply, no early return).

**Two real bugs found and fixed during reconstruction** (both would
have been genuinely wrong at runtime if shipped uncorrected):

1. First `sceOpen` draft dropped the priming store `_send_data[4] =
   path[0]` that 1.0's `fs_open` already has (`_open_data[4] =
   path[0];`, unconditional, before the `if (path[0] != 0)` guard) --
   without it, a call with an ALREADY-empty path (`path[0] == 0`)
   would leave the request buffer's path byte uninitialized instead
   of NUL, corrupting whatever the host read as the filename length.
   Found by comparing instruction-for-instruction against the
   reference rather than trusting the first draft's plausible-looking
   loop shape.
2. `new_iob()`'s verified-disable bracket (`do { di; sync.p; } while
   (_fs_eie());`) silently compiled to a real out-of-line function
   *call* to `_fs_eie()` instead of inlining, because the file never
   included `libkernl.h` (where `_fs_eie` is defined `static
   __inline__`) -- an implicit K&R declaration papered over the
   missing prototype at compile time with no error, only surfacing as
   an unexpected 16-byte stack frame and a stray `jal` in the
   diff. Fixed by adding the missing `#include`; this also improved
   `sceIoctl`'s ratio from 0.71 to 0.79 and `get_iob` to fully EXACT,
   confirming the same helper is used (successfully, once included)
   elsewhere in this function too.

**Header fix, not just a member fix:** `sifdev.h` declared `sceOpen`
as `(const char *, int, ...)` -- variadic. The real object reads
exactly 2 arguments; MIPS o32/EABI varargs functions must
unconditionally spill their register-argument save area regardless of
whether the body calls `va_start` (confirmed empirically: a trivial
2-line variadic test function still spills 6 GPRs + 4 FPRs), which
the reference object plainly does not do. `graph003.c`/`libgraph.c`
already worked around this by declaring their own local 2-arg
`extern` prototype rather than trusting `sifdev.h`'s, and 1.0's
`eestub.c` (byte-exact, already landed) also only ever read 2 args --
three independent pieces of evidence the header was simply wrong, not
describing some other vintage's real ABI. Fixed by dropping the `...`
in `sifdev.h`; this alone shrank `sceOpen`'s stack frame from 208
bytes to 96 and closed most of its residual gap.

**Result:** `get_iob`, `sceClose`, `sceFsReset` land fully **EXACT**;
`.data`/`.bss` both EXACT (4B / 1596B -- the `.bss` layout matched on
the first correctly-ordered attempt: `_send_data[1028]`,
`_rcv_data[4]` `aligned(64)`, `_intr_data[144]` `aligned(64)`,
`_iob[16]`, `_cd`, `_fsversion[4]`, in that declaration order, which
the reference object's own retained local-symbol table happened to
name for us -- `_send_data`/`_rcv_data`/`_intr_data`/`_iob`/`_cd`/
`_fsversion`, SCE's real variable names, not guessed). The other 9
functions carry register-allocation/scheduling residuals with
instruction counts close to the reference throughout (28/28, 74/70,
12/12, 96/92, 56/56, 36/40, 76/76, 98/94, 38/38) after fixing the two
real bugs above and applying one more recurring, genuinely load-
bearing source-shape fix: declaring the shared send-buffer as a local
`u_int *sd = (u_int *)_send_data;` pointer at the *top* of each
function (before the `get_iob`/flag-guard checks), matching the
reference's own apparent scheduling of that address computation --
this alone took `sceClose` from a 0.52-ratio structural residual to
fully EXACT, and materially improved `sceLseek`/`sceOpen`/`sceRead`/
`sceWrite` too.

`make libs` builds `libkernl.a`/`libkernl_sky.a` clean with `eestub.c`
fully removed from `KERNLFUNCS` (its own `-Wno-incompatible-pointer-
types` special-case Makefile rules removed along with it, now dead)
and no new undefined symbols beyond the expected set (confirmed with
`ee-nm -u`: `memcmp`/`memcpy`/`memset`/`__ps2_klibinfo__`/
`sceSifInitRpc`/`sceSifWriteBackDCache`/`sceSifCheckStatRpc` join the
already-present `sceSifBindRpc`/`sceSifCallRpc`). `padstub.o` remains
built and shipped (unaffected, still 1.0-vintage) but is now genuinely
orphaned code -- nothing calls `pad_init`/`pad_open`/etc. any more,
matching what the STATUS TABLE already said about it. Zero warnings
on all three toolchains, both hardware and `-DFREESCE_SKY_STUBS`
builds (no SKY-specific branch needed -- `new_iob`'s inlined `ei` is
the same operation 1.0's `eestub.c` already did unconditionally with
no SKY guard, on an already-shipped file, so the precedent carries
over rather than needing new justification). `Makefile`'s
`kernl-check` line repointed from `PARITYREF` (1.0) to `PARITYREF20`
(2.0), and the `eestub.o` check line removed entirely.

## Milestone 1.5 intr.o + thread.o RESULTS (landed 2026-08-21)

Sixth and seventh members landed this session, and the first pass to
touch `klib.c` a *second* time (the first was `cache.o` superseding
`SyncDCache`/`iSyncDCache`).  Both are brand new at 2.0 -- no 1.0
equivalent exists for either name -- and both peel a slice of names
out of `klib.o`'s raw syscall table into real logic, the same shape
of change as `cache.o`'s but applied twice more.

**`intr.o`**: `ee/src/lib/kernl/intr.c`.  `EnableIntc`/`DisableIntc`/
`EnableDmac`/`DisableDmac`/`SetAlarm`/`ReleaseAlarm` and their six
i-variants move out of `klib.o`'s raw syscall table (same slot
numbers as 1.0: 20-25 thread-context, -26..-31 interrupt-context,
confirmed directly from the DTL-S12010 object) into real wrapper
functions.  The six thread-context wrappers bracket the renamed raw
slot (now `_EnableIntc` etc., each its own tiny `KERNLFUNCS` member)
in a fully inlined DIntr/EIntr-shaped critical section -- confirmed
from the reference's `.rel.text`: zero external relocations besides
the six raw syscalls, so (like `cache.o`) it cannot be routed through
a shared `DIntr()`/`EIntr()` call.  The six i-variants are trivial:
call the renamed interrupt-context raw slot, one `sync`, return.

Landed 6/12 functions fully **EXACT** (all six i-variants); the six
real thread-context wrappers hit the reference's *exact* instruction
count every time (26/26 or 28/28), carrying only one register-
allocation residual repeated identically in all six: the reference
writes the initial `mfc0 $s0,$12` (Status) result straight into the
callee-saved register it needs to survive the call, ours routes it
through a scratch register first.  Tried the same "bundle the mfc0
and the mask into one atomic asm block" fix that closed this exact
gap for `cache.o`'s `TagLo` read, specifically *because* `cache.o`'s
own findings already flagged that the identical trick made its
*Status* read (the same COP0 register intr.o reads here) measurably
*worse* -- confirmed the precedent still holds rather than assuming
it without re-checking: bundling made every one of intr.o's six
functions worse too, so reverted after one honest attempt, per this
tree's established bar.  One real source-order finding: the reference
orders the six thread-context wrappers `DisableIntc`/`EnableIntc`/
`DisableDmac`/`EnableDmac`/`SetAlarm`/`ReleaseAlarm` (Disable before
Enable) but the six i-variants `iEnableIntc`/`iDisableIntc`/...
(Enable before Disable) -- a real asymmetry, not a copy-paste slip;
matching it exactly (rather than a uniform order either way) was
needed before `memberdiff.py`'s relocation-target labels (`jal 0
<X>`) stopped producing spurious same-function-different-label noise
for every sibling function in the file.

**`thread.o`**: `ee/src/lib/kernl/thread.c`.  `InitThread()` lazily
creates one dedicated helper thread (`topThread`, initial priority 0
then raised to 1, running on a static 1024-byte stack) whose only job
is calling `WakeupThread()`/`RotateThreadReadyQueue()` in real thread
context on behalf of `iWakeupThread`/`iRotateThreadReadyQueue`, which
move out of klib.o's raw table the same way intr.o's six did --
except these two only ever had interrupt-context raw slots at 1.0
(-44/-52), no thread-context equivalent ever existed for either name.
Interrupt context can't safely run those two calls directly (they may
reschedule), so both wrappers write a one-shot `{cmd, id}` command
into a shared static struct and `iSignalSema()` `topThread`'s
semaphore instead of calling through.  `iWakeupThread` additionally
has a fast path the object reveals but names nowhere: it first issues
an undocumented raw interrupt syscall at slot -47 (no `klib.o` wrapper
name claims that slot; called directly inline via `_fs_sc1`, not
through a named stub) passing the target tid, and only takes the
defer-to-`topThread` path when that syscall's result equals the tid
unchanged; otherwise it falls back to the plain raw slot
(`_iWakeupThread`, -52) directly with that same tid.
`iRotateThreadReadyQueue` has no such fast path -- it always defers.

Two real, load-bearing source-shape fixes found by comparing against
the object function-by-function:

1. **`topThread`'s three-way dispatch needed a `switch`, not an
   if/else-if/else.** The dispatch (`cmd==0` -> `WakeupThread`,
   `cmd==1` -> `RotateThreadReadyQueue`, else -> `kprintf` the literal
   SCE typo `"## internel error in libkernl.a!\n"`, recovered verbatim
   from `.rodata`) written as `if (cmd==0) ... else if (cmd==1) ...
   else ...` compiled to a real content gap against the reference (28
   ins vs 30, and the wrong branch sense on the first test besides).
   Rewriting the identical three-case logic as a `switch` statement
   made it fully **EXACT** (30/30).  Consistent with this tree's
   growing evidence that gcc 2.9's statement-level choices are not
   just a style preference -- proof once again that "how you spell an
   equivalent conditional" is sometimes the actual lever, not a red
   herring.
2. **`InitThread`'s two failure guards needed "if (success) { rest of
   function }" instead of C's usual "if (error) return -1;" early-
   return idiom.** The early-return spelling (guard the `CreateSema`
   result, guard the `CreateThread` result, each with its own early
   `return -1`) cost 2 real instructions (52 vs the reference's 50)
   and left every branch's sense inverted vs the reference besides.
   Rewriting both guards as "if (success) { ... continue ... }" with
   ONE shared `return -1` tail at the very end of the function --
   matching the reference's own single shared error-tail target,
   confirmed from its disassembly -- recovered the exact instruction
   count (50/50); the "big case belongs in the `if`-arm so it becomes
   the fall-through block" finding from `eeloadfile.o`'s
   `sceSifLoadModuleBuffer` applies just as much to a chain of guard
   clauses as it did to that function's size-based branch, which is
   worth remembering the next time a guard-clause function shows an
   instruction-count gap.  Register/stack-slot allocation choices
   inside the now-correctly-shaped function are still a residual.

`.data`/`.rodata`/`.bss` all **EXACT** (4B / 34B / 1036B).  The `.bss`
layout needed `stack[1024]` declared *first*, then the `{cmd, id}`
struct, then the semaphore-id `int`, matching the reference's actual
memory order (`stack.6`@0, the struct@0x400, the semaphore id@0x408)
-- the first declaration order tried (semaphore id, then struct, then
stack) put the 1024-byte stack array *last* in `.bss` and came out 4
bytes oversized in total, the same "gcc lays out file-scope statics in
source declaration order, not by size" lesson `iopheap.o`'s aligned-
array ordering already taught, now confirmed a second time on a
completely different member.

Landed 2/4 functions fully **EXACT** (`topThread`,
`iRotateThreadReadyQueue`); `InitThread` hits the reference's exact
instruction count with only register/stack-slot residuals (see fix
#2 above); `iWakeupThread` carries a real but well-understood
2-instruction gap (32 vs 30) tied to the shared `_fs_sc1()` syscall
helper in `libkernl.h`: gcc cannot prove the raw syscall's inline asm
leaves `$a0` (the `tid` parameter) unclobbered across the call --
`_fs_sc1`'s asm only lists `tid` as an *input*, so once consumed the
compiler must conservatively assume it may have changed -- so it
saves a copy in `$t0` before issuing the -47 probe, where the
reference trusts the EE kernel ABI (a `syscall` instruction, unlike a
`jal`, doesn't clobber `$a0`) to leave it alone.  Fixable only by
giving `_fs_sc1` a per-call-site no-clobber contract, which risks
every other already-landed byte-exact caller of that shared helper
throughout the tree -- left as a documented residual rather than
touched, consistent with this tree's policy of not chasing a register/
scheduling gap once it traces to shared, already-proven infrastructure
rather than this member's own source shape.

`klib.c`'s own shipped-name count dropped from 128 to 114 (14 names
removed across both branches: the 12 real+i-variant Intc/Dmac/Alarm
names to `intr.c`, `iRotateThreadReadyQueue`/`iWakeupThread` to
`thread.c`).  `RotateThreadReadyQueue`/`WakeupThread`/
`CancelWakeupThread`/`iCancelWakeupThread` are unaffected carryovers
and stay in `klib.c` unchanged -- confirmed directly from 2.0's
`klib.o` symbol table (slots 43/51/53/-54 respectively, unchanged
from 1.0).  Needed five new tiny raw-syscall member files this
session that didn't already exist (`_SetAlarm.c`/`_ReleaseAlarm.c`/
`_iSetAlarm.c`/`_iReleaseAlarm.c`/`_iRotateThreadReadyQueue.c`)
alongside eight (`_EnableIntc`/`_DisableIntc`/`_EnableDmac`/
`_DisableDmac`/`_iEnableIntc`/`_iDisableIntc`/`_iEnableDmac`/
`_iDisableDmac`) plus `_iWakeupThread` that turned out to already be
sitting in the tree from a much earlier session (before this
project's current careful-RE methodology existed, part of the
original repo import) -- checked each one's syscall number directly
against the real DTL-S12010 object before trusting it, and all nine
were already byte-correct.  `eekernel.h` gained `InitThread`'s
declaration (genuinely missing -- it's not part of crt0's boot
sequence, an application-callable entry point instead) and
`libkernl.h` gained `_SetAlarm`/`_ReleaseAlarm`/`_iSetAlarm`/
`_iReleaseAlarm`/`_iRotateThreadReadyQueue` prototypes alongside the
already-present Intc/Dmac ones.

`make libs` builds both `libkernl.a` and `libkernl_sky.a` clean, no
duplicate symbols (checked directly: every name touched this session
resolves to exactly one `T` definition in the archive, both flavours),
no new undefined symbols, zero warnings on the parity compiler
(990721) and freesce's own installed toolchain, hardware and
`-DFREESCE_SKY_STUBS` builds of both new members (SKY stubs are plain
no-ops for all names in both files, matching `EnableInt.c`'s
established "a real `ei` on the taken path is unsafe on the SKY sim"
reasoning already applied to `cache.o`'s SKY branch).  No regressions
in any other member's `memberdiff.py` score (re-ran the full
`kernl-check` suite, every previously-landed member's exact-function
count is unchanged).

## Milestone 1.5 iopreset.o RESULTS (landed 2026-08-21)

Eighth 2.0 member landed this session, and the third brand-new member
(no 1.0 equivalent for any of its four names) -- picked as the
smallest of the three still-unstarted new members (tlbfunc.o 6548B,
tlbtrap.o 5788B, iopreset.o 3320B) at pick time.  Disassembled cold, no
source in any globe branch and no useful ps2sdk cross-reference this
time: ps2sdk's own IOP reboot mechanism (`ee/iopreboot` + an IOP-side
`reboot` IRX module) is a completely different, later-era design built
around loading a real IRX over RPC, not SCE's 2.0-vintage direct SIF-
DMA "reset packet" -- confirmed by reading ps2sdk's own sources at
`/u/aap/othersrc/ps2sdk`, not assumed from the name similarity.

`ee/src/lib/kernl/iopreset.c`.  `sceSifResetIop(arg, mode)` is the real
primitive: builds a 104-byte packet (a 1-byte `size` always 104, 3 pad
bytes, an always-zero reserved word, a second reserved word "opcode"
always `0x80000003`, an arg length, the caller's `mode` word, and up
to 80 bytes of argument string) in a static `.bss` buffer, transmits it
via `sceSifSetDma` straight to the IOP's registered receive address
(`sceSifGetReg(SIF_SYSREG_SUBADDR)`) -- confirmed bypassing the
higher-level `sceSifSendCmd` path entirely, zero relocations to it --
then writes three more values to tear down handshake state for a
fresh renegotiation: `sceSifSetReg(SIF_SMFLG, 0x10000)`, `0x20000`,
then clears sysreg slot `0x80000002` (a third SIF sysreg mirror this
session couldn't name -- kept as a literal, `sifdev.h`'s existing
`SIF_SYSREG_SUBADDR`/`MAINADDR` are `0x80000000`/`0x80000001`, this is
neither) and `SIF_SYSREG_SUBADDR` itself.  `sceSifRebootIop(img)` is a
thin wrapper: bounds-checks `img`'s length (rejecting anything that
would push the concatenated `"rom0:UDNL " + img` past its 80-byte
local buffer with a printed `"too long parameter '%s'"` instead of
truncating), bounces `sceSifInitRpc(0)`/`sceSifExitRpc()` to reset the
RPC layer, concatenates the fixed BIOS loader stub name `"rom0:UDNL "`
(the trailing space, confirmed from `.rodata`, IS the argument
separator baked into the literal -- not a stray byte) with `img`, and
calls `sceSifResetIop` on the result.  `sceSifIsAliveIop`/`SyncIop` are
one-shot bit tests on the same `SIF_SMFLG` register `sifcmd.c`'s own
handshake and `tty.o`'s verified-disable bracket already read -- bits
`0x10000` and `0x40000` respectively (both need a `lui` to
materialize; the first pass over this disassembly misread both as the
plain integers 1 and 4 before double-checking that `lui` loads its
immediate into the UPPER 16 bits, not the lower -- caught and
corrected before landing, worth naming since it would have been a
completely silent wrong-bit bug otherwise).

Two genuinely new external dependencies surfaced, both resolved the
same way `eeloadfile.o`'s `__ps2_klibinfo__` was -- reused existing
infrastructure rather than duplicating it, without disturbing an
already-landed member's own byte-parity bookkeeping:

1. **`sceSifStopDma` is klib.o's own 1.0-era `RFU107`** (an anonymous
   4-int-placeholder raw syscall slot, syscall number 107) **getting
   its real 2.0 name.** Confirmed directly from the DTL-S12010 object:
   `sceSifStopDma` is a plain 4-instruction raw syscall at slot 107,
   the same slot 1.0's klib.o already has as `RFU107`.  Moved out of
   `klib.c` into its own tiny member, `sceSifStopDma.c` -- the same
   "peel one name off the raw syscall table" move `cache.o`/`intr.o`/
   `thread.o` already made three times over for `SyncDCache`/
   `iSyncDCache` and the twelve Intc/Dmac/Alarm/i-variant names, just
   for a plain syscall with no DIntr/EIntr wrapper needed this time (so
   no underscore-prefixed sibling, unlike those).  `klib.c`'s own
   shipped-name count drops from 114 to 113 (130 total minus 17 now
   superseded, up from 16); its header comment and `KERNLFUNCS` updated
   accordingly.
2. **`sceSifExitRpc` does not exist anywhere in 1.0's `sifrpc.o`**
   (confirmed: absent from its symbol table, alongside `sceSifRemoveRpc`/
   `RemoveRpcQueue`/`_sceRpcGetFPacket2`, all of which are ALSO new at
   2.0 but not needed for this member).  Its real body is trivial --
   `sceSifExitCmd(); _sceSifInitCheck = 0;` -- confirmed from the
   DTL-S12010 `sifrpc.o` disassembly (2 instructions of real work: one
   `jal`, one `sw`).  Unlike `klibinfo20.c`'s standalone shim (needed
   there because `__ps2_klibinfo__` had no natural home that wouldn't
   disturb `klib.c`'s scoring), `sceSifExitRpc` genuinely needs access
   to `sifrpc.c`'s own file-`static _sceSifInitCheck` flag, which a
   separate file cannot reach without either breaking that flag's
   encapsulation or duplicating state that must stay shared with
   `sceSifInitRpc`.  Added directly into `sifrpc.c` as one new function
   instead: safe because `sifrpc.c` is still explicitly "not started"
   for its own Milestone 1.5 rebuild (ships as 1.0-vintage today, see
   its own status-table row) and this one addition doesn't collide
   with or change the shape of any of its already-scored 1.0 functions
   -- the same reasoning `cache.o` used to justify touching `klib.c`,
   applied here to an *addition* instead of a *removal*.

**Result:** `sceSifIsAliveIop` and `sceSifSyncIop` land fully **EXACT**
after one register-allocation-lever fix each, found by the same
"spell the branch, don't spell the bool" pattern `thread.o`'s
`InitThread`/`topThread` already established this session: both were
first written as a boolean `(sceSifGetReg(SIF_SMFLG) & MASK) != 0`
expression, which this compiler happened to fold into a shift+andi (or
andi-then-compare) shape instead of the reference's `lui`+`and`+`sltu`;
rewriting as `if (reg & MASK) return 1; return 0;` recovered the
reference's exact shape for both, first try.  `sceSifResetIop` hits the
reference's *exact* instruction count (76/76) with only a register-
allocation residual: this build promotes the SIF subaddr value into a
callee-saved `$s2` across the `WriteBackDCache`/`SetDma` calls, where
the reference keeps it in a plain temporary, `$t3` (tried reordering
the `sceSifDmaData` field assignments to match the reference's own
store order exactly -- no effect on the register choice, accepted as a
residual after the honest attempt, consistent with this tree's usual
bar).  `sceSifRebootIop` improved substantially across two drafts: the
first, a simple-counter/array-index version, landed at 58/61
instructions (ratio 0.27) with the WRONG stack frame size entirely
(112B vs the reference's 128B); rewriting the length check and both
copy loops in pointer-increment style -- critically, computing the
`"rom0:UDNL "` source pointer once, *before* the `sceSifInitRpc`/
`sceSifExitRpc` calls (so it needs a callee-saved register to survive
them, exactly matching the reference's own `$s1`) rather than
re-deriving it fresh afterward -- recovered the reference's *exact*
frame size (128B, `$s0`/`$s1`/`$ra` saved at the same 80/96/112
offsets) and improved to 59/61 (ratio 0.40).  The remaining gap there
is the same register-choice class as `sceSifResetIop`'s, in the
length-check and copy-loop bodies, confirmed by inspecting the FULL
aligned instruction diff (a small helper script reusing
`memberdiff.py`'s own `norm`/`disasm`/`SequenceMatcher` machinery
without its default 12-line-per-function print cap) rather than
trusting the truncated default output, which stops well short of where
the two functions' bodies actually re-converge.

`.rodata` (41B: the `"rom0:UDNL "` and `"too long parameter '%s'\n"`
strings) and `.bss` (104B: the single `rdata` packet buffer) both
**EXACT** on the first attempt.  `make libs` builds `libkernl.a`/
`libkernl_sky.a` clean; `sceSifStopDma`/`sceSifExitRpc`/
`sceSifResetIop`/`sceSifIsAliveIop`/`sceSifSyncIop`/`sceSifRebootIop`
each resolve to exactly one `T` definition (checked with `ee-nm`), no
new undefined symbols beyond the expected set (`sceSifWriteBackDCache`/
`sceSifSetDma`/`sceSifGetReg`/`sceSifSetReg`/`sceSifInitRpc`/
`sceSifExitRpc`/`sceTtyInit`/`printf` join the already-present set).
Zero new warnings on all three toolchains (990721 parity compiler,
freesce's own installed `ee-gcc`, ps2dev's `mips64r5900el-ps2-elf-gcc`
15.2.0 with `-Wall`) -- the two pre-existing `noreturn`-function
warnings in `klib.c` and the pre-existing `kprintf.c` shift warning are
unrelated and confirmed present before this session's changes too (via
a `git stash` A/B rebuild).  No SKY-specific branch needed: none of
these four functions touch `DIntr`/`EIntr` or cache instructions
directly, the same reasoning `iopheap.o`/`filestub.o` already
established for ordinary SIF RPC/DMA traffic.  No regressions in any
other member's `memberdiff.py` score (re-ran the full `kernl-check`
suite; `klib.o`'s own count moved from 113/114 to 112/113 exact,
expected and correct since `RFU107` no longer exists on freesce's side
to compare against 1.0's reference copy of it).

## Milestone 1.5 tlbfunc.o + tlbtrap.o RESULTS (landed 2026-08-21)

Ninth and tenth members landed this session, and the last two
brand-new (no 1.0 equivalent) members other than the already-empty
`iopinfo.o` placeholder.  Picked together because `tlbtrap.o`'s
exception-vector bodies and `tlbfunc.o`'s `InitTLBFunctions` install
table directly reference each other (`kTLBRefillHandler`/
`kDebugHandler` are `tlbfunc.o` data `tlbtrap.o` reads; `kTLBException`/
`kDebugException`/`kExitTLBHandler` are `tlbtrap.o` code `tlbfunc.o`
calls or installs) — the same "land the pair together" reasoning
`intr.o`+`thread.o` used earlier in this milestone.

### tlbtrap.o: genuinely hand-written assembly, not C

Confirmed *before* writing a line of it, not assumed: `ee-readelf -s`
on the reference shows its FILE symbol as `tlbtrap.s`, where every
other member landed so far reads `*.c`.  `ee/src/lib/kernl/tlbtrap.s`,
built through the same `%.s` Makefile rule `ASFLAGS` already provides
(`-x assembler-with-cpp`), matching `crt0.s`'s house style (`.set
noat`/`.set noreorder`, numeric register names, explicit delay-slot
placement, `.ent`/`.end`).

Three privileged exception-vector bodies share one register-save area
in `.bss` (`hstack`/`EEREG`/`EER00`, three names for the same address,
0x1000 into the section — preceded by an unexplained 4096-byte gap
with no symbol referencing it anywhere in the reference at all,
reproduced as an unused `.space` since nothing in this compilation
unit explains what it holds; most likely the real hardware exception-
vector page itself, given this member's whole purpose):

- `kTLBException` (the TLB-refill vector body `SetTLBHandler` installs
  at cause 1/2/3, tlbfunc.o's `SetVTLBRefillHandler` calls): saves all
  29 general registers (`sq`, skipping `$0`/`k0`/`k1`) plus HI/LO/
  HI1/LO1/SA and the interrupted EPC, then rewrites its *own* saved
  EPC to point at `xlaunch` and `eret`s to it.  Because `eret` clears
  Status.EXL, execution resumes at `xlaunch` in *ordinary* call
  context — a real stack, built from the tail of the same save area —
  so `xlaunch` can `jal` the user's `kTLBRefillHandler` as a plain C
  call.  `xlaunch` itself is a tiny (32-byte) relocatable stub,
  correctly typed `OBJECT` not `FUNC` in the reference (`.type
  xlaunch, @object`, no `.ent`/`.end`) — a real, deliberate distinction
  confirmed from the symbol table, not cosmetic: `memberdiff.py`'s
  `symtable()` only collects `FUNC` symbols for its per-function bounds
  check, so `xlaunch` is silently *included* in `kTLBException`'s own
  0x000–0x140 span rather than scored as a separate function, and
  still came back fully **EXACT** as part of that span.  When the
  user's handler returns, `xlaunch` issues `syscall -84`; syscall 84 is
  installed (via `InitTLBFunctions`, see below) as `kExitTLBHandler`,
  which restores every saved register/HI/LO/SA/EPC and does the real
  final `eret` back to the *original* interrupted PC.
- `kExitTLBHandler`: the real "return from TLB exception" body,
  reachable only through that `syscall -84`.  Reverses
  `kTLBException`'s save exactly.
- `kDebugException`: the same save prologue, but self-redirects to a
  *local* label a few instructions further down (not a separate
  stub like `xlaunch`) and dispatches through `kDebugHandler[]`
  (tlbfunc.o data, 16 slots, indexed by `(Cause & 0x7c)` i.e.
  `(Cause>>2)&0x1f`) instead of one fixed handler — `SetDebugHandler`
  can register a different function per debug cause.  A `break
  0xfffff` right after the dispatch `jalr` is the safety net for a
  handler that shouldn't return (real debug/breakpoint handlers drop
  into a monitor, they don't come back).  **One real, confirmed-from-
  the-object behavioural difference from `kTLBException`: it never
  saves its EPC to `EEEPC` at all.**  There is no `kExitTLBHandler`-
  style resume path for a debug exception in this object, so there is
  nothing to restore later — the first draft mirrored
  `kTLBException`'s unconditional EEEPC save here too (a plausible
  guess before diffing) and cost exactly 2 spurious instructions,
  found and removed via `memberdiff.py`.

Landed **3/3 functions fully EXACT** (`kTLBException`, `kExitTLBHandler`,
`kDebugException`) and `.bss` (4652B) **EXACT** — a clean landing after
one wrong guess (the EEEPC save above) was found and fixed by diffing,
no further residuals of any kind.

### tlbfunc.o: raw-syscall table + kernel-mode COP0 bodies

`ee/src/lib/kernl/tlbfunc.c`.  Two tiers, matching klib.o's own
raw-syscall-table shape but newly split into its own member:

- **Public entries** (`PutTLBEntry`/`SetTLBEntry`/`GetTLBEntry`/
  `ProbeTLBEntry`/`ExpandScratchPad`, plus i-variants for the first
  four — `ExpandScratchPad` has none) are plain 4-instruction raw
  syscalls, 85–89 and their negatives, exactly like klib.o's other
  syscall-table entries.  All 9 landed **EXACT** first try.
- **Kernel-mode bodies** (`kPutTLBEntry`/`kSetTLBEntry`/
  `kGetTLBEntry`/`kProbeTLBEntry`/`kExpandScratchPad`, all `static`):
  real privileged COP0 TLB read/write code (`mtc0`/`mfc0` to
  Index/EntryHi/EntryLo0/EntryLo1/PageMask/Wired, `tlbr`/`tlbwi`/
  `tlbwr`/`tlbp`).  Confirmed only reachable via `InitTLBFunctions`'
  own `{syscall-number, handler}` install table (6 entries: 84 =
  `kExitTLBHandler` from tlbtrap.o, 85–89 = the five bodies above),
  each installed through a further raw "SetSyscall" syscall, 116, via
  the `static void setup(int, void *)` helper — landed **EXACT**
  (4/4) on its own.

`kPutTLBEntry`'s validation (tested against `EntryHi`'s top byte, i.e.
which fixed 16MB-aligned region the caller is trying to map into)
rejects exactly the seven values `{0x00,0x10,0x20,0x30,0x50,0x60,0x70}`
and accepts everything else, including `0x40` and every non-round top
byte — confirmed directly from the object's branch table (a classic
gcc sparse-switch binary-decision-tree lowering, pivoting on `0x30`,
the median of the 7 sorted values), not guessed.  `0x70` is not a
coincidence: it's exactly `kExpandScratchPad`'s own fixed `EntryHi`
(`0x70004000`) — `PutTLBEntry` is the general "map some memory
somewhere" entry, and it may not be used to shadow scratchpad's (or
the other six reserved) window.  Reproducing the *exact same*
decision-tree shape from a plain C `switch` proved to be a rabbit hole
not worth chasing once the accept/reject *behaviour* was independently
confirmed correct against the object — several case orderings were
tried honestly, none converged, so it's accepted as a structural
residual (44/46 ins) at the same bar this tree already applies to
sifcmd.o's `_sceSifCmdIntrHdlr` and others.

`kExpandScratchPad(addr)` is the biggest body: 4K-aligns and range-
checks `addr` (must be ≤ ~1MB), probes for an existing entry at the
fixed `EntryHi` (`0x70004000`) via `kProbeTLBEntry`, then either
allocates a new **wired** TLB slot (bumping the Wired boundary and
using the old boundary value as the new entry's index — the classic
"reserve one more wired entry" idiom), updates/rewrites the existing
one, or — when `addr==0` on an already-existing entry — tears it down:
`Wired--`, `EntryHi` set to a per-index unique sentinel
(`0xe0010000 + ((idx-1)<<13)`) so two invalidated entries never alias
each other or valid kernel space, `EntryLo0`/`EntryLo1` zeroed, and
returns 0 without falling into the write path at all.  Landed at
74/76 instructions (ratio 0.71) — register-allocation/branch-shape
residuals only, same class documented throughout this tree.

Near-exact landings, all in the same accepted register/branch-shape
residual class (matching or within a couple of the reference's own
instruction count): `kSetTLBEntry` (18/18), `kProbeTLBEntry` (20/20),
`DumpTLB` (38/38 — one `$s2`/`$s3` register swap for its two format-
string pointers was tried-and-reverted after an attempted fix broke
`.rodata`'s byte-exactness for no shape improvement), `kGetTLBEntry`
(18 ins vs the reference's 20 — this compiler found a *smaller*
equivalent encoding for the same guard, reusing a branch delay slot
the reference's own compile didn't).  `.data` (120B: `kTLBRefillHandler`
+ a 4-byte alignment gap + `kDebugHandler[16]` + the 48-byte install
table) and `.rodata` (112B: `DumpTLB`'s two format strings) both
**EXACT**.

### Two real findings, not cosmetic residuals

1. **An unbundled `mfc0` whose result is immediately consumed by the
   very next (compiler-generated) instruction picks up a spurious
   extra `nop`.**  The same lever `cache.c`'s `_fs_tagaddr()` already
   established for a COP0 *read* extends to a COP0 *write group* too:
   five back-to-back `mtc0`s to independent registers each grew a
   spurious `nop` apiece as separate `asm volatile` statements
   (`kSetTLBEntry`: 24 ins instead of 18) until bundled into ONE
   `.set noreorder` / `.set reorder` block.  The same fix recovered
   `kPutTLBEntry`'s and `kExpandScratchPad`'s write sequences; combined
   with an `"=m"` memory-output form for reads immediately stored
   through an output pointer (rather than `"=r"` into a register the
   compiler then stores separately), it also recovered
   `kGetTLBEntry`'s/`kProbeTLBEntry`'s read-back sequences.  Applying
   the *identical* bundling to a lone guard-clause `mfc0` (nothing to
   bundle it *with*, just wrapped by itself) also suppressed its
   spurious `nop` in several places — a cheaper, more general form of
   the same lever than first realized when `cache.c` found it.
2. **A genuine 990721 MISCOMPILE, caught only by reading the
   disassembly past `memberdiff.py`'s own ratio summary.**
   `SetDebugHandler`'s first draft read `old = kDebugHandler[cause]`
   unconditionally, exactly matching the reference's source-level
   intent and its own object (which loads it once, straight-line,
   before the branch).  The compiler instead sank that load into only
   the `(cause-1) < 3` arm (where it precedes a store to the same
   slot) and silently *dropped it* from the `else` arm entirely — every
   call with `cause` in `[4,13]` returned uninitialized `$s0` as the
   "old handler" value, a real bug, on a build that otherwise reported
   a plausible-looking 0.79 ratio (34/34 instructions, most of them
   matching).  Neither an explicit local pointer (`&kDebugHandler[cause]`
   instead of direct indexing) nor reordering fixed it; a
   `__asm__ volatile("" ::: "memory")` compiler barrier immediately
   after the load did — it forces the load back above the branch,
   landing at 30/34 instructions afterward (genuinely *shorter* than
   the buggy 34-instruction version, since duplicating a compensating
   load into the second branch — which is what a correct compiler
   would have to do to keep the sunk-load optimization — is exactly
   what the reference's own straight-line-load shape avoids needing).
   Worth remembering for the rest of this tree: a plausible
   instruction-count ratio is not proof of correctness by itself: this
   one would have shipped a real, silent bug if the disassembly hadn't
   been read past memberdiff.py's own summary line.

### Header/infrastructure additions

- `_fs_sc5` added to `libkernl.h` (the 5-arg raw-syscall wrapper
  `SetTLBEntry`/`GetTLBEntry` need) — confirmed the EABI's 5th integer
  argument lands in `$8`, the same register other members already use
  for a function's 5th C *parameter*, just not yet needed for a raw
  *syscall trampoline* before this member.
- `SetVTLBRefillHandler`/`SetVCommonHandler` — real functions `klib.c`
  has implemented since the 1.0 milestone landed (`_fs_sc2(13, ...)`/
  `_fs_sc2(14, ...)`), but which no SDK header had ever declared
  (nothing needed them until now) — added to `eekernel.h`, alongside
  the whole new TLB-entry/`DumpTLB`/`SetTLBHandler`/
  `InitTLBFunctions` declaration section.
- `$(LIBDIR)/sky_%.o: %.s` added to the Makefile: `tlbtrap.s` is the
  tree's first `.s`-sourced `KERNLFUNCS` member, and the existing
  `sky_%.o: %.c` pattern rule doesn't cover it.  No `FREESCE_SKY_STUBS`
  branch needed *inside* `tlbtrap.s` itself (it has no C preprocessor
  conditionals at all, and `SetTLBHandler`/`SetDebugHandler`'s own SKY
  stubs in `tlbfunc.c` never reference these vectors, so nothing on
  the SKY side actually calls into `tlbtrap.o`) — it still needs a
  `sky_tlbtrap.o` build product to satisfy `libkernl_sky.a`'s uniform
  per-member archive list.

`make libs` builds both `libkernl.a` and `libkernl_sky.a` clean;
`ee-nm` confirms every one of `tlbfunc.o`'s 19 names and `tlbtrap.o`'s
4 resolve to exactly one definition each, no new undefined symbols
beyond the expected set.  Zero new warnings on the parity compiler
(990721) and freesce's own installed `ee-gcc` (`SetVTLBRefillHandler`/
`SetVCommonHandler`'s missing declarations were the only warnings
seen, fixed by the `eekernel.h` addition above).  No regressions in
any other member's `memberdiff.py` score (re-ran the full
`kernl-check` suite; the only failure is `kprintf.o`'s own pre-existing
16-byte `.rodata` gap, confirmed via `git stash` to predate this
session, not a regression from this work).

## Milestone 1.5 kprintf.o RESULTS (landed 2026-08-21)

Eleventh member landed this session, and the only carryover whose
symbol table is byte-for-byte identical between vintages: `ee-nm`
against both `kernl10/kprintf.o` and `kernl20/kprintf.o` shows the
same 9 functions (`_printf`, `kprintf`, `scePrintf`, `ftoi`, `itof`,
`printfloat`, plus the local `kputchar`/`serialPutchar`/
`deci2Putchar` backends), no adds, no drops -- every other 2.0
carryover so far has grown or shrunk its symbol table. Picked as the
next target for exactly that reason: the smallest possible diff
surface among the three remaining real members (klib/sifcmd/sifrpc),
since whatever changed had to be pure per-function content, not a new
public entry point to design around.

### Two real bugs, not cosmetic residuals

1. **`scePrintf` leaked its output-hook override in 1.0; 2.0 fixes it
   at the root.** Both vintages route all output through a single
   file-static `void (*_putchar)(int)`, statically initialized to
   `serialPutchar` (confirmed from `.data`'s own relocated initial
   value, identical in both objects). 1.0's `scePrintf` sets
   `_putchar = deci2Putchar` unconditionally and **never restores
   it** -- confirmed directly from the object, no `lw`/`sw` pair
   around the `_printf` call, just one `sw`. 1.0's `kprintf` papers
   over this by defensively re-setting `_putchar = serialPutchar` on
   *every single call*, even though `_putchar` already starts that
   way from its own static initializer -- a redundant self-store that
   only makes sense as a workaround for scePrintf's leak. 2.0 fixes
   the actual bug: `scePrintf` now saves the old `_putchar` value
   before overwriting it and restores it after the `_printf` call
   returns (confirmed from the object: `lw $s1,4($s0)` before the
   override, `sw $s1,4($s0)` after), making the override properly
   scoped to the one call. With `scePrintf` no longer leaking state,
   `kprintf`'s defensive reset became provably unnecessary and 2.0
   drops it entirely (confirmed: 2.0's `kprintf` object code has no
   `_putchar`-touching instructions at all). Reproduced by deleting
   the `_putchar = serialPutchar;` line from `kprintf()` and adding
   save/restore of a local `old` variable around `_printf()` in
   `scePrintf()` -- both functions immediately hit the reference's
   *exact* instruction count (14/14, 24/24) under the right compiler
   (see next finding), leaving only register-allocation-class
   residuals and a false-positive `jal`-target diff from the `kprintf`
   size change shifting `_printf`'s own address.

2. **The whole member byte-matches 991111, not 990721 -- the first
   real evidence of a toolchain-vintage shift within Milestone 1.5.**
   Every other 2.0 member landed so far matched with the same 990721
   parity compiler 1.0 requires, because none of them exercise C
   varargs. `kprintf.o` is the tree's only member that does
   (`stdarg.h`, `va_start`/`...`), and that's exactly the codepath
   where 990721 and freesce's own installed 991111 diverge: 990721
   conservatively saves the FP argument-shadow registers
   (`swc1 $f12/$f14/$f16/$f18`) in every variadic function's prologue
   regardless of whether any caller could plausibly pass a float
   through them; 991111 doesn't. Confirmed with an isolated probe
   (minimal variadic wrapper, both compilers, same flags/e_flags): the
   990721 build carries the four `swc1`s, the 991111 build doesn't --
   matching 1.0's real object (has them) and 2.0's real object
   (doesn't) exactly. `.rodata` also shrinks by exactly 16 bytes
   between the two references (0x164 -> 0x154, same 74 relocations /
   73-entry jump table both times, so the switch shape is unchanged);
   that's precisely the size of the duplicate `1e6`-constant-pool
   residual already documented as 1.0-specific in this file's own
   header comment (two dead 8-byte pool entries) -- gone under 991111,
   not a source change. Chronologically this isn't a surprise: 1.0's
   disc predates the 990721 (1999-07-21) compiler snapshot only
   slightly, while 2.0's disc (Aug 2000) had a full year to move on to
   a later snapshot -- 991111 (1999-11-11) is the next one freesce
   already vendors (`ee-gcc.git` branch `2.9-ee-991111-01`, installed
   at `/usr/local/freesce/ee/gcc`), and it turns out to be the right
   one. `kernl-check`'s `kprintf.o` line now builds with
   `KERNL_CC=$(PARITYCC20B)` (`/usr/local/freesce/ee/gcc/bin/ee-gcc`)
   against `$(PARITYREF20)/kprintf.o`, both new Makefile variables;
   every other member keeps the 990721 default. This doesn't change
   what freesce actually *ships* -- the production build already uses
   freesce's own installed toolchain for every member, 991111 among
   them -- it only changes which reference compiler the *parity check*
   uses for this one member.

### Remaining residuals (accepted class, not chased further)

0/9 functions are byte-identical, but every function hits the
reference's *exact instruction count* except `itof` (2 extra,
confirmed dead code -- zero call sites in the real binary, same
finding as the 1.0 landing) and `_printf` (378 ours / 370 ref, the
same "one extra saved register, allocator doesn't coalesce the
o/x/d/u cases' value+pointer pair" gap already documented and accepted
for the 1.0 landing, evidently not closed by the 991111 switch
either). `kputchar`/`serialPutchar`/`ftoi` are register-allocation-only
deltas (ratio 0.3-0.6, same accepted class as elsewhere in this tree);
`serialPutchar`'s specifically: the reference notices that on the
`c != '\n'` path `$a0` already holds the right value for the trailing
`kputchar(c)` tail-call and skips copying it through a callee-saved
register, while ours still shuttles it through `$s0` unconditionally
-- a real but minor missed-optimization gap, not a functional issue.
`printfloat` (82 ours / 86 ref) and `_printf`'s tail-call shape were
independently confirmed structurally right: both objects show the
same two-exit frame-restore-then-`j` tail-call pattern for
`printfloat`'s trailing `kprintf("e+%d",...)`/`kprintf("e%d",...)`
calls, just with different register choices and (for `printfloat`) one
`bgezl` (branch-likely) where the reference uses a plain `bltz` --
the same delay-slot-fill-driven `.l`-form class already documented in
this file's "eestub.o reconstruction findings" section.

Also fixed one small pre-existing, unrelated warning found while in
this file: `itof`'s dead branch had `v = 1 << 52;`, undefined behaviour
in C (a 32-bit `int` shifted by 52) that 990721/991111 both warn on;
changed to `1ULL << 52`. Confirmed via `git stash` that the warning
predates this session (present in both the pre-session file and after
reverting just this line) -- not something introduced by the
`_putchar` fix, just adjacent tech debt worth closing while editing
the same file. No behavioural change (the branch is dead for all real
inputs, `e <= 31` for any `int` argument).

`make libs` builds both `libkernl.a` and `libkernl_sky.a` clean with
freesce's own installed (991111) toolchain -- zero warnings after the
`itof` fix. Full `kernl-check` re-run confirms no regressions in any
of the other 16 already-landed members (1.0's 12 plus 2.0's other 10).

## Milestone 1.5 sifcmd.o RESULTS (landed 2026-08-22)

Twelfth member landed, the sixth carryover. Picked next because a
preliminary `ee-nm` symbol diff (run back when Milestone 1.5 was first
scoped) showed the smallest surface of the three remaining real
members (klib/sifcmd/sifrpc): no public function added or dropped,
just two new file-static names (`_cmd_init_check`/`_csdata`) and one
rename (`_packet_buffer` -> `_pckt_buffer`). `.data`/`.bss` both EXACT
(640B, confirming the full internal layout including the new statics'
placement and an 8-byte alignment gap before `_sys_buffer`).

### Real changes, not cosmetic residuals

1. **A genuine init/exit idempotency guard, where 1.0 had a dead
   flag.** 1.0's `.data` already carries a symbol named
   `_sceSifInitCheck`, but nothing in the 1.0 object ever reads or
   writes it -- confirmed dead when this file was first landed (see
   the existing header comment, now updated). 2.0 renames it to
   `_cmd_init_check` and makes it real: `sceSifInitCmd` checks it
   under a verified-disable bracket and, if already set, just
   re-enables interrupts and returns -- skipping the entire handshake,
   including `AddDmacHandler`. Without this, 1.0's `sceSifInitCmd`
   would register a *second* DMAC5 handler and redo the whole IOP
   handshake on a second call, a real latent bug. `sceSifExitCmd` now
   resets the flag after tearing down, so a later `sceSifInitCmd` can
   fully reinitialize.
2. **A new SIF0 DMA channel pre-flight check**, inserted right after
   `EnableDmac(5)`: if `D_STAT`'s SIF0 (channel 5) completion bit is
   set, clear it (write-1-to-clear); then, if the SIF0 channel's
   `D5_CHCR` "start/busy" bit (`D_CHCR_STR_M`, bit 8) is *not* set,
   call the already-existing `sceSifSetDChain()` (a klib.o raw-
   syscall-table name, unchanged by this member) to enable it.
   Confirmed bit-for-bit, not just plausible-looking, against ps2sdk's
   independently-written `ee/kernel/src/sifcmd.c`
   (`/u/aap/othersrc/ps2sdk`), which implements this *exact* same pair
   of checks: `if (_lw(DMAC_COMM_STAT) & STAT_SIF0) _sw(STAT_SIF0,
   DMAC_COMM_STAT); if (!(_lw(DMAC_SIF0_CHCR) & CHCR_STR))
   sceSifSetDChain();` -- its `DMAC_COMM_STAT`/`STAT_SIF0` (0x1000e010,
   0x20) and `DMAC_SIF0_CHCR`/`CHCR_STR` (0x1000c000, 0x100) match
   freesce's own pre-existing `eeregs.h` macros `D_STAT`/
   `D_STAT_CIS5_M` and `D5_CHCR`/`D_CHCR_STR_M` exactly -- strong
   independent corroboration for a hardware-register-level finding
   reached from disassembly alone.
3. **The fast-reinit `CHANGE_SADDR` packet moves from a stack local to
   file-static storage (`_csdata`).** In the branch taken when the IOP
   already has our SUBADDR (i.e. sceSifInitCmd is running again after
   an IOP-side reset, not an EE-side one), the packet handed to
   `sceSifSendCmd` used to be a plain stack local in 1.0. At 2.0 the
   call site compiles to a genuine tail call (`addiu sp,sp,N` in the
   delay slot before a `j`, popping the frame before jumping) -- a
   stack local's storage would not survive long enough for the callee
   to read it, so the reference promotes it to a static
   `sceSifCmdCSData` instead (sized 20B: a 16B `sceSifCmdHdr` + one
   pointer, matching `_csdata`'s exact bss footprint).
4. **`sif0_handleid` shrinks from a 2-slot array to a single `int`.**
   Index 1 was dead in 1.0 too (never read anywhere in that object);
   2.0 drops it.
5. **`sceSifInitCmd`'s top-of-function `di` upgrades from 1.0's bare
   unconditional form to the verified retry loop** (`di; sync.p;`
   repeated until `Status.EIE` actually clears -- `di` does not take
   effect until the pipeline drains) already established this session
   for cache.c/tty.c/glue.c. Inlined raw asm here too, not a `DIntr()`
   call (confirmed: zero `DIntr`/`EIntr` relocations in the object).
6. **`_sceSifCmdIntrHdlr` (the DMAC5 interrupt handler) now `ei`s
   immediately on entry**, before copying or dispatching the packet --
   nested-interrupt-friendly. 1.0 runs the entire handler with
   interrupts still masked from the outer ISR chain.

### One real lever recovered mid-session

The first draft wrote the new guard as an early-return: `if
(_cmd_init_check) { ei(); return; }` followed by the unconditional big
setup. That compiled with gcc treating the SKIP path as the
fall-through and the big setup as a forward jump target -- backwards
from the reference, which falls through into the big setup and jumps
*away* only for the already-initialized case (`bnez
_cmd_init_check,SKIP_LABEL` near the very top, `SKIP_LABEL` sitting
right before the shared `ei`+restore+return tail). Rewriting as a
plain `if (check) { ei(); } else { big setup }` with nothing textually
after it recovered the branch direction immediately, closing about 8
of the resulting 12-instruction gap in one change. Same "textual
branch order picks gcc's fall-through arm" lever eeloadfile.o's
session already documented (see [[freesce-re-method]]) -- now
confirmed to apply to an early-return-shaped guard clause too, not
just an if/else with two full bodies on both arms.

### Remaining residuals (accepted class, re-confirmed as pre-existing)

7/16 functions land EXACT: `_set_sreg`, `_change_addr`, `sceSifGetSreg`,
`sceSifSetSreg`, `sceSifGetDataTable`, `sceSifSetCmdBuffer`,
`sceSifSetSysCmdBuffer` -- all seven are completely untouched by any
2.0 change and were already landed at 1.0. Every other function's
residual was independently re-confirmed this session by diffing the
*unmodified* 1.0 source against the 1.0 reference again (not assumed
carried forward): `sceSifAddCmdHandler`/`RemoveCmdHandler` (register-
choice only, ratio 0.58/0.60, unchanged from 1.0's own landing),
`_sceSifSendCmd` (0.67 here vs 1.0's 0.78 -- same unchanged source,
collateral register-pressure shift from elsewhere in the file, not a
new gap), `sceSifSendCmd`/`isceSifSendCmd` (0.94, the standard "`jal`
target address only" false positive this tree documents repeatedly),
`sceSifWriteBackDCache` (hand-written asm, 0.86, unchanged from 1.0's
own accepted residual) and `_sceSifCmdIntrHdlr` (0.23 here vs 1.0's
already-documented 0.28 -- the exact same fully-understood cause: a
redundant bitfield-mask-then-`slt`/`movn` dead-code sequence gcc's
reference build emits that always resolves to the simpler
`(size+15)>>4` this file writes directly; the ratio is lower only
because the reference function itself grew by the new early-`ei` and
a couple of restructured branches, not because the residual got worse
in kind). `sceSifExitCmd` is one `nop` short (13/14 instructions,
otherwise byte-identical) -- pure trailing alignment padding in the
reference object, the same false-positive class documented elsewhere
in this tree (see [[freesce-re-method]]'s "assembler-inserted padding
is not source"). `_sys_buffer` needed
`__attribute__((aligned(64)))` to reproduce an 8-byte gap the
reference's own `.bss` layout shows between `_data_table` and
`_sys_buffer`, found via `readelf -s` symbol-boundary arithmetic (no
`.size` directives from this compiler, so a gap only shows up as the
next symbol's address minus the true content size) -- the same method
that caught the filestub/padstub/iopheap `.bss` sizing bugs during the
2026-08-16 review round.

`make libs` builds both `libkernl.a` and `libkernl_sky.a` clean with
zero warnings on the 990721 parity compiler, freesce's own installed
991111 toolchain, and a direct `ee-gcc` (gcc 15, ps2dev) build with
`-Wall`. `Makefile`'s `kernl-check` line for sifcmd.o was retargeted
from `$(PARITYREF)` to `$(PARITYREF20)`, matching every other rebuilt-
in-place 2.0 carryover; the full suite re-run afterward shows no
regressions in any of the other 16 already-landed members.

## Milestone 1.5 sifrpc.o RESULTS (landed 2026-08-22)

Thirteenth member, the seventh carryover, and the biggest single-
member landing since filestub.o -- a real architectural shift, not a
mechanical rebuild. Picked as the last of the two smaller remaining
real members (klib/sifrpc) before klib.o's own much larger diff.
`.data`/`.bss` both EXACT (6188B), confirming the full struct layout
and new static array placement byte-for-byte.

### `_data_table` grows from 9 to 11 words

`ctab`/`ctablen` splice in between `rdatatablen` and `rdataidx`
(pushing `rdataidx` from word[7] to word[9] and `actq` from word[8] to
word[10]) -- confirmed via `readelf -s` symbol-boundary arithmetic on
both objects and cross-checked field-for-field against ps2sdk's own
`struct rpc_data`, which has the *exact* same 11 fields in the same
order (its own `unused1`/`unused2` naming for 1.0's dead pair, and its
own `client_table`/`client_table_len` splicing in at the identical
position) -- confirming 1.0 predates this addition and ps2sdk's modern
layout already matches 2.0's, not something ps2sdk invented on its own.

### Real changes, not cosmetic residuals

1. **Client-side waits move from thread-based to semaphore-based.**
   `ee-nm -u` on both objects: 1.0 imports `GetThreadId`/`SleepThread`/
   `iWakeupThread`; 2.0 drops `GetThreadId` entirely and imports
   `CreateSema`/`DeleteSema`/`WaitSema`/`iSignalSema` instead.
   `sceSifBindRpc`/`sceSifCallRpc`/`sceSifGetOtherData` now create a
   one-shot binary semaphore (`maxCount=1, initCount=0`), wait on it,
   then delete it, instead of sleeping the calling thread;
   `_request_end`'s wakeup becomes `iSignalSema(cd->rpcd.sema_id)`
   instead of `iWakeupThread(cd->rpcd.tid)`. The SERVER-dispatch side
   (`sceSifRegisterRpc`/`SetRpcQueue`/`GetNextRequest`/`RpcLoop`, still
   `iWakeupThread`/`SleepThread` via each queue's own `key` field) is
   UNCHANGED -- both names are still imported at 2.0, and ps2sdk's own
   independent reimplementation (which fully modernized everything
   else) still uses raw thread wakeup for this exact path, corroborating
   it rather than being a ps2sdk shortcut. `sceSifCallRpc`'s blocking
   path also gets a real behavioural cleanup along the way: `call->
   rmode` becomes a plain constant `1` instead of 1.0's `call->rmode =
   cd->rpcd.tid = GetThreadId();`, which happened to (mis)use a raw
   thread id as the boolean "someone's listening" flag
   `sceSifExecRequest` tests -- not guaranteed nonzero-safe the way a
   thread id (which could theoretically be 0 for the very first thread)
   was. freesce's own `sifrpc.h` renames `sceSifRpcData.tid` to
   `sema_id` (same offset/size, only the runtime meaning changes) --
   checked first that nothing else in the tree reads `.rpcd.tid`.
2. **A new per-client response-packet table** (`ctab`/`ctablen`,
   backed by a new static `_free_buffer2` -- SCE's own name, recovered
   from the reference object's retained local symbol table, not
   guessed) lets a CALL response go straight to the slot matching the
   client's own request-packet index, instead of always cycling
   through the shared `_free_buffer` ring. `_sceRpcGetPacket` now
   stamps a freshly-allocated packet's `recid` with its slot index
   packed into the upper 16 bits plus a new `PACKET_F_CTAB` tag bit
   (`(i << 16) | PACKET_F_CTAB | PACKET_F_ALLOC`, a fresh construct),
   replacing 1.0's plain `recid |= PACKET_F_ALLOC` read-modify-write --
   confirmed real, not a misreading, by rebuilding 1.0's own unmodified
   source against its own reference again this session (still the
   plain read-modify-write form there, unchanged). `_request_call`
   gains one new line, `sd->rid = request->recid;`, matching ps2sdk's
   own `sd->rid = request->rec_id;` exactly. A new `_sceRpcGetFPacket2`
   either indexes directly into `ctab` (when `PACKET_F_CTAB` is set and
   the index is in range) or falls back to the original
   `_sceRpcGetFPacket`; `sceSifExecRequest` picks between the two based
   on `sd->rid & PACKET_F_CTAB` -- and now wraps that whole allocation
   choice in a NEW critical section, fixing a real, previously-
   unprotected race: 1.0 leaves `_sceRpcGetFPacket`'s ring-cursor update
   unguarded here, even though `_request_bind`/`_request_rdata` also
   call it from DMAC5 interrupt context. 1.0's dead `unused1`/`unused2`
   second-table fallback scan in `_sceRpcGetPacket` is dropped along
   with this (it never had a live second table in 1.0 either). This
   mechanism activates for every genuine client call (the tag bit is
   set unconditionally by `_sceRpcGetPacket`); `_request_bind`/
   `_request_rdata` are unchanged and still call `_sceRpcGetFPacket`
   directly, so BIND/RDATA responses still share the one ring.
3. **`sceSifInitRpc` gains a proper IOP-independent fast-reinit guard**,
   a new `SIF_SYSREG_RPCINIT` constant in `<sif.h>` (same idea as
   `SIF_SYSREG_SUBADDR`/`MAINADDR`): if already set, skip the whole
   readiness announce+wait; otherwise send a `SIF_CMDC_INIT_CMD`-shaped
   packet (`opt=1`, reusing the exact command `sceSifInitCmd`'s own
   handshake already dispatches, tagged to distinguish "RPC layer is
   up" from "CMD layer is up") in place of 1.0's SET_SREG-abuse trick,
   still followed by the same `sceSifGetSreg(0)` spin-wait for the
   IOP's reply, then latches the new register. Confirmed bit-for-bit
   against ps2sdk's own `sceSifInitRpc`, which does exactly this
   (`SIF_SYSREG_RPCINIT`/`cmdp[3]=1`/`SIF_CMD_INIT_CMD`, identical
   down to the packet layout). The announce packet reuses
   `_packet_buffer`'s SECOND slot (offset `RPC_PACKET_SIZE`, confirmed
   from the object's own address arithmetic) as scratch, the same
   pool-reuse trick 1.0's own fast-reinit path already uses on slot 0
   -- no RPCs are live yet at this point in init. `sceSifExitRpc`
   (added speculatively in the iopreset.o session, before this file had
   a real 2.0 shape to check it against) is confirmed byte-for-byte
   correct as already written -- no change needed.
4. **Two brand-new public functions**, `sceSifRemoveRpc(sd, qd)` and
   `sceSifRemoveRpcQueue(qd)` -- absent from 1.0's symbol table
   entirely. Both are plain unlink-by-value scans over a singly-linked
   list, returning the traversal cursor -- confirmed algorithm-for-
   algorithm and return-value-for-return-value against ps2sdk's
   independent implementations of the same two functions (`if
   ((server = qd->link) == sd) qd->link = server->link; else while
   (server) { if (server->link == sd) { server->link = sd->link; break;
   } server = server->link; } return server;`, same shape for the
   queue variant over `_data_table.actq`).
5. **A real, pre-existing bug found while rebuilding this exact
   function for 2.0, not a 2.0 change**: `sceSifGetOtherData` is
   missing `other->pktaddr = other;` right after allocating the packet
   -- confirmed present in BOTH the 1.0 and 2.0 reference objects (the
   identical instruction, same relative position, in both) -- but the
   currently-shipped 1.0-vintage `sifrpc.c` never had this line. Fixed
   here, which fixes both vintages at once since this file replaces
   the shipped 1.0-vintage source entirely.

### Two real structural levers found and fixed mid-session

1. **`sceSifInitRpc`'s new `SIF_SYSREG_RPCINIT` guard was first written
   with the di/sync.p verified-disable bracket and the
   `_sceSifInitCheck` early-return in the wrong relative order.** The
   first draft checked `_sceSifInitCheck` before entering the disable
   bracket; the reference does the di/sync.p retry loop FIRST, THEN
   checks the flag (`if (set) { ei(); return; }`), THEN calls
   `sceSifInitCmd()`, THEN `ei()`s, THEN opens a SECOND, separate
   di/sync.p bracket around the `_data_table` setup. Reordering to
   match closed the gap from 100/112 to the reference's exact 112/112
   instruction count immediately -- confirming (again) that a new
   guard's bracket placement matters as much as its condition's
   polarity, extending the "textual branch order picks gcc's fall-
   through arm" lever this same session already found for sifcmd.o.
2. **Confirmed, rather than assumed, that `_request_call`/
   `_request_end`'s "wrong branch direction"-looking residuals are NOT
   something this session introduced**, by rebuilding the untouched
   1.0 source against its OWN 1.0 reference again: the identical shape
   mismatch (a `bnezl`/`beqzl` inversion, `_request_call` scoring 0.25
   even there) is already present, unrelated to any 2.0 change. A
   useful negative result -- it stopped what would have been
   unproductive further chasing on a pre-existing, already-accepted
   residual.

### Remaining residuals (accepted class, several explicitly re-verified as pre-existing)

3/22 functions land EXACT: `_sceRpcFreePacket`, `_search_svdata`,
`sceSifCheckStatRpc` -- all three completely untouched by any 2.0
change. `sceSifInitRpc` (112/112) and `sceSifExitRpc` (10/10, one
`nop` short) both hit the reference's exact instruction count.
Several residuals were explicitly checked against 1.0's own unmodified
source and reference this session, rather than assumed inherited:
`_sceRpcGetFPacket` (12/12, pure register swap + minor reschedule --
untouched by any 2.0 change), `_request_end` (44/40 at 1.0, 46/40 at
2.0 -- same shape, 2 more reference instructions from the reordered
`cid` comparison chain), `_request_call` (32/32 at 1.0, 34/34 at
2.0 -- identical `bnezl`-vs-`beqzl` branch-direction mismatch in both,
confirmed NOT something this session's one-line `sd->rid` addition
caused by testing with and without it). `sceSifSetRpcQueue` (34/26)
and `sceSifRegisterRpc` (34/32) both regress from 1.0's own EXACT/near-
exact scores despite unchanged source, apparently an emergent
interaction between the new verified-disable bracket earlier in each
function and the unrelated linked-list scan loop's register
allocation later in the same function -- accepted after confirming the
loop's own C shape is unchanged and previously compiled perfectly.

`make libs` builds both `libkernl.a` and `libkernl_sky.a` clean with
zero warnings on the 990721 parity compiler, freesce's own installed
991111 toolchain, and a direct `ee-gcc` (gcc 15, ps2dev) build with
`-Wall`. `Makefile`'s `kernl-check` line for sifrpc.o was retargeted
from `$(PARITYREF)` to `$(PARITYREF20)`, matching every other rebuilt-
in-place 2.0 carryover; the full suite re-run afterward shows no
regressions in any of the other 17 already-landed members.

## Milestone 1.5 klib.o RESULTS (landed 2026-08-22)

`klib.o` LANDED: `ee/src/lib/kernl/klib.c` rebuilt in place against
the DTL-S12010 reference (`$(PARITYREF20)/klib.o`). Fourteenth
Milestone 1.5 member, eighth carryover, and the **last real member of
the 17** -- this completes Milestone 1.5. 121/122 functions land
EXACT (only `SetGsCrt`, an untouched function carrying the same
`short`/`uint16_t` compiler width-safety residual documented in 1.0's
own landing, is not), and `.data` is EXACT (16B, `__ps2_klibinfo__`).
By far the cleanest full-member landing across both milestones.

### The real 2.0/1.0 diff, confirmed via `ee-nm` against both reference objects

Every one of 2.0's 137 raw-syscall symbols was extracted mechanically
(`ee-objdump -d` + the `li $v1,N` immediate) and diffed slot-by-slot
against 1.0's 130, not eyeballed. Five names rename in place, same
slot: `Load`(6)->`LoadExecPS2`, `Exec`(7)->`ExecPS2`,
`ForceRead`(110)->`SetOsdConfigParam2`, `ForceWrite`(111)->
`GetOsdConfigParam2`, `SetHeap`(123)->`ExecOSD`. One name demotes back
to an anonymous RFU slot -- the only 1.0 name 2.0 drops outright
rather than renaming or keeping: `ChangeThreadStack`(63)->`RFU063`.
Twenty-one names are newly assigned at slots that were unused `RFUnnn`
placeholders in 1.0: `SetOsdConfigParam`/`GetOsdConfigParam`/
`GetGsHParam`/`GetGsVParam`/`SetGsHParam`/`SetGsVParam` (74-79),
`EnableIntcHandler`/`DisableIntcHandler`/`EnableDmacHandler`/
`DisableDmacHandler` (92-95) plus their four i-variants (which have no
1.0 RFU stand-in at all -- 1.0 never reserved negative slots there),
`SetPgifHandler` (114), and `iGsGetIMR` (a new i-variant of the
already-named `GsGetIMR`, no 1.0 counterpart). Signatures for all 21
come from `ee/include/eekernel.h`, cross-checked against ps2sdk's
independently-written `kernel.h` (`/u/aap/othersrc/ps2sdk`) --
`SetOsdConfigParam(void *addr)`, `ExecPS2(void *entry, void *gp, int
num_args, char *args[])`, etc. Byte-parity never depends on the
signature (the wrapper's compiled bytes are the same 4 instructions
regardless, per the file's own header comment), so this only matters
for future callers, not for this landing's score -- but it is a real
correction versus 1.0's own guessed `Exec(gp, entry, argc, argv)`
parameter order, which ps2sdk's `ExecPS2(entry, gp, ...)` reverses.

### One real bug found and fixed, not a residual

`RemoveSbusIntcHandler` shares `AddSbusIntcHandler`'s syscall slot
(10) in the CURRENTLY-SHIPPED 1.0-vintage source -- confirmed from
1.0's own `klib.o` (`ee-nm` shows both `AddSbusIntcHandler` and
`RemoveSbusIntcHandler` compiling `li $v1,10`), not assumed. A genuine
SCE pre-release defect, the same class as the two 1.0-landing bugs in
issues.txt #18/#21, not a freesce miswrite. 2.0 gives
`RemoveSbusIntcHandler` its own slot, 11; this file (now 2.0-vintage)
reproduces the fix and lands `RemoveSbusIntcHandler: EXACT` against
the real 2.0 object.

### Six pre-RE files absorbed back in

`AddIntcHandler2.c`, `AddDmacHandler2.c`, `EndOfHeap.c`,
`SetVSyncFlag.c`, `iGsPutIMR.c`, `isceSifDmaStat.c` all dated to
freesce's initial import (2026-08-15, `git log --follow` confirms) --
pre-RE convenience splits made before this byte-parity track existed,
never a documented Milestone 1.5 decision the way the underscore-
prefixed intr.c/thread.c slots and `sceSifStopDma.c` were. Since the
real 2.0 `klib.o` genuinely contains all six symbols as plain raw
syscalls (confirmed via the slot-by-slot `ee-nm` diff above -- these
are not "real logic" replacements the way cache.o's SyncDCache is),
they were folded back into `klib.c` and their standalone files
deleted, exactly the policy 1.0's own landing used for its 29 absorbed
files (issues.txt #18). `klibinfo20.c`'s lone symbol,
`__ps2_klibinfo__` (the eeloadfile.o link-completeness shim added
because klib.c stayed 1.0-vintage at the time -- see "Milestone 1.5
eeloadfile.o RESULTS" above), moved into `klib.c` directly and that
shim file is deleted too, per its own header comment's stated plan.

**Deliberately NOT absorbed**, unlike those six: the 14 raw
underscore-prefixed slots intr.c/thread.c call down into (`_EnableIntc`
etc., `_iRotateThreadReadyQueue`, `_iWakeupThread`) and `sceSifStopDma`
-- all 15 confirmed present in the real 2.0 `klib.o`'s own symbol
table, but they stay in their own tiny KERNLFUNCS members per
Milestone 1.5's own prior, documented decision (see the intr.o/
thread.o and iopreset.o RESULTS sections above), not re-litigated
here. `SyncDCache`/`iSyncDCache` are NOT among these 15 and needed no
decision either way: the real 2.0 `klib.o` drops both syscall slots
entirely (confirmed absent from the `ee-nm` dump), since cache.o's
real logic fully supersedes them with no raw stand-in surviving --
unlike the intr/thread names, which the real object keeps as raw
underscore-prefixed pass-throughs alongside intr.c/thread.c's real
public wrappers.

### `noreturn` and the pre-existing warning class

`LoadExecPS2` and `ExecOSD` are `noreturn` per ps2sdk's kernel.h (they
transfer control to the loaded/rebooted program and never return to
the caller) -- written the same way `Exit`/`ExitThread` already were
in the 1.0 landing: call the raw syscall, then fall off the end with
no explicit `return`. Both of those already-landed functions carry a
pre-existing "`'noreturn' function does return`" warning under
freesce's own installed gcc and a direct ps2dev gcc 15 `-Wall` build
-- confirmed by rebuilding the UNMODIFIED prior `klib.c` in isolation:
the warning was already there for `Exit`/`ExitThread` before this
session, not introduced by it. The two new `noreturn` functions carry
the identical warning, the same accepted class, not a new one. The
990721 parity compiler itself (gcc 2.9) does not emit this warning at
all -- the actual parity build is zero-warnings in both the old and
new code.

### Build and regression check

`make libs` builds both `libkernl.a` and `libkernl_sky.a` clean.
`Makefile`'s `kernl-check` line for klib.o was retargeted from
`$(PARITYREF)` to `$(PARITYREF20)`; the full suite re-run afterward
shows no regressions in any of the other 16 already-landed members
(every score matches its previously-recorded value exactly). No
undefined symbols beyond the pre-existing newlib/libgcc externs.
`SetGsCrt`'s lone residual is untouched, pre-existing 1.0-landing
territory (issues.txt #18), not something this session's changes
touched or introduced.

**This closes out Milestone 1.5.** All 17 real SDK 2.0 members plus
the empty `iopinfo.o` placeholder are landed and integrated;
`libkernl.a`/`libkernl_sky.a` build entirely from 2.0-vintage sources
except `padstub.o` (no 2.0 counterpart exists). Next real
milestone-forward work is Milestone 2 (2.4 diff-forward, 22 members).
