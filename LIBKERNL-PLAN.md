# LIBKERNL — reconstruction plan (1.0-first, then diff-forward)

Agreed with aap 2026-08-16.  This file is the tracker: per-member status,
method, decisions.  Update as members land.

## Current state (read this first)

- **SDK 1.0 (DTL-S12000, 12 members): DONE**, landed + integrated
  2026-08-21.  Table below; landing narratives in LIBKERNL-HISTORY.md.
- **SDK 2.0 (DTL-S12010, 17 members) / Milestone 1.5: DONE**, all 17
  real members landed 2026-08-21/22 (plus the empty iopinfo.o).  The
  shipped libkernl.a/libkernl_sky.a build from 2.0-vintage sources
  except padstub.o (no 2.0 counterpart; stays 1.0).  Per-member
  status: the 2.0 table below; full RESULTS write-ups in
  LIBKERNL-HISTORY.md.
- **SDK 2.4.2 (DTL-S2324, 21 members) / Milestone 2: SOURCE-COMPLETE**
  (2026-08-26), all members retargeted to the genuine 2.4.2 archive.  Eleven
  members fully byte-exact.  IMPORTANT: the target is the genuine
  2.4.2 disc's archive -- the /usr/local/sce_24 reference turned out
  to be 2.5-era ("PsIIlibkernl2540"); see the 2.4.2 status table
  below for the whole story, per-member state, and where the 2.5.4
  shapes went (git history, much of it already Milestone-3-exact).
- Next: Milestone 3 (3.0.3, 30 members) -- five 2.5.4-shape objects
  from git history are already byte-exact starts.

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
5. SEMANTIC audit: scripts/relocaudit.py (make kernl-audit) -- per-
   function relocation multisets + branch shape, the classes register
   allocation and scheduling can never change.  A "texture" ratio from
   step 2 is NOT acceptance: it can hide a missing call (sifcmd.o's
   post-reboot hang scored 0.58; sifrpc.o's _sceRpcGetPacket was
   missing its whole DIntr/EIntr bracket at 0.58 too).  A member is
   accepted only with 0 STRONG audit findings; WEAK findings need an
   eyeball + a note.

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

Milestones in order; per-milestone narratives in LIBKERNL-HISTORY.md.

- Milestone 1 -- SDK 1.0 (12 members): DONE 2026-08-21.
- Milestone 1.5 -- SDK 2.0 (17 members): DONE 2026-08-22.
- Milestone 2 -- SDK 2.4.2 (21 members): source-complete, see table.
- Milestone 3 -- SDK 3.0.3 (30 members): the delta pass (timer,
  timeralarm, erx, kprintf2, gp, converterr, iopnotify, thread
  additions, alarm.o, and the 2.5-era grown shapes of exit/initsys/
  iopheap/intr/tlbfunc/kprintf/filestub, several of which are already
  byte-done -- see the 2.5.4 note below).

## STATUS TABLE — SDK 2.4.2 / Milestone 2 (retargeted 2026-08-26)

**The true 2.4 reference is the DTL-S2324 disc's libkernl.a**
(`/u/aap/lib/ps2/SCE Tool-Libs 2.4.2 - DTL-S2324/2.4.2/tlibs
2.4.2-1/sce/ee/lib/libkernl.a`, 21 members, version blob
"PsIIlibkernl2420").  The previously-used `/usr/local/sce_24`
reference turned out to be a 2.5-era build ("PsIIlibkernl2540") --
14 of its members are byte-identical to 2.4.2's, 7 differ, and
alarm.o doesn't exist at 2.4.2 at all (it is the 2.5 split of
intr.o's InitAlarm half).  Everything below verifies against the
2.4.2 archive; the 2.5.4-shape sources live in git history at
c9fea2c^ and five of those objects (exit/iopheap/intr/tlbfunc/alarm)
are byte-identical to 3.0.3's, i.e. Milestone 3 material already in
the bank.  Parity compiler: 2.9-ee-991111-01 (the SDK's own shipped
toolchain; also freesce's installed compiler, so 991111-verified
members ship byte-exact).

| member       | status vs 2.4.2 reference |
|--------------|---------------------------|
| klib.o       | 135/138 exact + .data ("PsIIlibkernl2420") -- COMPLETE member set: the 12 raw slots (_EnableIntc family, _iRotateThreadReadyQueue/_iWakeupThread/_iSuspendThread, sceSifStopDma) absorbed from their tiny Milestone-1.5 split members at the reference's exact table positions (relocaudit ONLY-IN-REF finding); the 3 residuals are the SetGsCrt/SetAlarm/iSetAlarm width-safety class documented since 1.0 |
| glue.o       | 13/16 + .data (VSync/VSync2/sbrk texture; VSync's tail now behavior-faithful `return EIntr()`/`return flag`) |
| cache.o      | 6/6 EXACT (all sections) |
| intr.o       | 13/13 EXACT + .data 1960B -- includes InitAlarm and its whole blob/table machinery (alarm.o is the 2.5 split); no QueryIntrContext at this vintage |
| thread.o     | 2/5 + all sections (InitThread/iWakeupThread/iSuspendThread texture) |
| deci2.o      | 10/10 EXACT (byte-identical 2.0..2.5.4 incl. relocations) |
| tty.o        | 3/7 + .rodata/.bss (the four big fns carry their documented 2.0-era texture) |
| kprintf.o    | serialPutchar EXACT, .rodata now EXACT 340B; relocaudit fixes: %d's digit loop divides SIGNED (__divdi3/__moddi3 like the ref, %u keeps the __u* pair), printfloat's scale-down is a guarded do-while (the ref's fifth dpcmp, against inline-built 1.0); _printf's residual is one un-merged putchar tail |
| sifcmd.o     | 8/16 + .data/.bss (ExitCmd placement fixed; InitCmd/SendCmd/IntrHdlr texture) |
| sifrpc.o     | 11/22 + .data/.bss; _sceRpcGetPacket now EXACT -- relocaudit found it missing the reference's whole DIntr/EIntr bracket (real race: unconditional ei on exit) and stamping pre-increment packet ids; sceSifExecRequest 110/110 with the real 2.4 send-retry loops |
| filestub.o   | retargeted to 2.4.2: .data/.rodata/.bss all EXACT, 5 fns exact, rest at matching counts (mixed 990721/991111 interim-builder texture).  Vintage content landed: single 1088B receive buffer (no bufdbl), one-word handshake, ungated brackets, MK-less NOWAIT arms, sceRead's 164B writeback, sceIoctl's ip0 static, struct-assign completions |
| iopheap.o    | 4/6 + .data/.bss; no sceSifQuery* at this vintage (2.5 additions) |
| eeloadfile.o | 15/18 + all sections (twins at 130/130 register-bijection texture); rsize-8 + epc-store-on-success behavior fixes |
| iopreset.o   | 2/4 + sections (RebootIop/ResetIop texture) |
| iopinfo.o    | empty placeholder, nothing to build |
| tlbfunc.o    | 19/19 EXACT + all data (tlbsrc 808B; no _kExecArg at this vintage) |
| tlbtrap.o    | 3/3 EXACT (2.4 = 2.0 bytes + underscore symbol renames) |
| diei.o       | EIntr EXACT; DIntr structural 0.67 (documented exhaustive hunt) |
| initsys.o    | 7/7 EXACT + .data -- embryonic table discovery (unbounded scan, result unstored, exported _setup) |
| libosd.o     | 6/6 EXACT (identical 2.4.2..3.0.3) |
| exit.o       | 5/5 EXACT -- minimal pass-through wrappers (SetArg/_kExecArg are 2.5) |

Milestone 2 is SOURCE-COMPLETE against the genuine 2.4.2 archive and
AUDIT-CLEAN: `make kernl-audit` (relocaudit.py, added 2026-08-26 after
the sifcmd runtime bug showed byte-ratios can hide semantic bugs)
reports 0 STRONG findings across all 351 functions of all 20 real
members; 265/351 are byte-exact under uniform 991111 (`make
kernl-check`, now retargeted at the kernl242 extraction -- members
with mixed interim-builder texture score higher per-function with
990721 where documented).  padstub.o is dropped (dead since eestub
retired; not in the reference archive).  Members freesce ships beyond
the reference set, on purpose: InitMainThread/InitHeap/EnableInt
(crt0 support -- SCE's crt0.s open-codes those syscalls) and
QueryIntrContext.c (2.5-era API the 3.2-ee libstdc++ links against).
The librw demoreel links against this tree's six libraries + crt +
app.cmd with zero undefined symbols (libc/libm/libgcc from the
toolchain), verified 2026-08-26.

## Backport audit — which 2.4 fixes port to 1.0/2.0 (2026-08-26)

The relocaudit/live-run fixes on `sdk-2.4` were checked against the
kernl10/kernl20 reference objects (reloc multisets + disassembly,
during the GitHub-push status pass) to separate pre-existing freesce
bugs from genuine vintage evolution.  Verified port list for when
`sdk-1.0`/`sdk-2.0` are next touched:

- **kprintf.o — PORTS TO BOTH** (2.4 fix 3829c08): both refs call
  `__divdi3`+`__moddi3` (signed %d on the already-negated value)
  alongside the `__u*` pair, and both have FIVE dpcmp sites (the
  guarded-do-while scale-down).  freesce's 1.0/2.0 `_printf` funnels
  %d through unsigned and has four dpcmp — shape-wrong at both
  vintages, and plausibly the source of the documented 1.0-era
  _printf/printfloat residuals (the extra saved register, the
  356B-vs-340B .rodata pool).
- **sifrpc.o rpcid stamp — PORTS TO BOTH** (half of 7db00fe): both
  refs stamp the POST-increment pid (`addiu v1,pid,1 … sw v1,24`)
  with the wrap-to-1 case; freesce's 1.0/2.0 stamp the pre-increment
  value.  The OTHER half of 7db00fe does NOT port: the DIntr/EIntr
  bracket is 2.4-new — both refs open-code di/unconditional-ei
  (1.0's is even a bare di, no retry loop), so the
  re-enables-interrupts-on-exit behavior is genuine vintage shape
  there; keep it.
- **sifcmd.o cold branch — PORTS TO 2.0 ONLY** (8513403): the 2.0
  ref's sceSifInitCmd has GetReg×3/SetReg×2 — the 2.4-style
  wait-SMFLG/read-SUBADDR/send-INIT_CMD shape, not freesce-2.0's
  MAINADDR+MSFLG dance (which needs SetReg×5).  The 1.0 ref has
  GetReg×3/SetReg×5 — the dance IS 1.0 vintage; leave 1.0 alone.
- **Tooling**: `scripts/relocaudit.py` + the `kernl-audit` acceptance
  gate exist only on `sdk-2.4` (f4561bf) — port alongside the fixes
  and sweep all members; these findings exist precisely because
  byte-ratio "texture" can hide semantics and 1.0/2.0 acceptance
  predates the audit.
- Landed everywhere already: the stdint.h `__GNUC__ >= 4` handoff
  guard (committed on all four sdk branches, 2026-08-26).

None of the source changes are applied on `sdk-1.0`/`sdk-2.0` yet —
each needs the vintage build + byte-diff loop, and those branches are
explicitly lower priority (the 2026-08-24 call).

## History moved

Everything below what used to be this line -- the dated "Progress,
..." narratives, the per-member "Milestone 1.5 ... RESULTS" writeups,
and the recorded findings/corrections -- now lives in
LIBKERNL-HISTORY.md (same section titles, same order).  This file
stays the compact tracker: state, decisions, toolchain, method, and
the status tables.
