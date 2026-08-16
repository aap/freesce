# Review: libdev + new libkernl members (2026-08-16)

> **Dated audit snapshot, not live status.** All fixes recommended below
> (A1, A2, A5, A6, A7, A9, B1-B4, and the #9 build-warning items) were
> applied the same day and re-verified since. Kept as a record of what
> was found and how. For current per-member status, see `../issues.txt`
> and `../LIBKERNL-PLAN.md`.

Review of the uncommitted work in `git status` as of 2026-08-16:

- `ee/include/{libdev,devvu0,devvu1,devgif,devvif0,devvif1,devfont}.h`
- `ee/src/lib/dev/{devvif0.c,devvu0.c,libdev_entry.s,libdev_erxexport.c}`
- `ee/src/lib/kernl/{filestub.c,kprintf.c,iWakeupThread.c,iSetTimerAlarm.c}`
- `Makefile` (libdev.a rule, VPATH, KERNLFUNCS additions)

Everything below was checked against the frozen reference objects with host
binutils. Nothing here is inferred from SDK sources.

## How to reproduce

```sh
T=$(mktemp -d)
mkdir -p $T/ref303 $T/ref24 $T/kernl303 $T/kernl24
(cd $T/ref303   && ar x /usr/local/sce/ee/lib/libdev.a)
(cd $T/ref24    && ar x /usr/local/sce_24/ee/lib/libdev.a)
(cd $T/kernl303 && ar x /usr/local/sce/ee/lib/libkernl.a)
(cd $T/kernl24  && ar x /usr/local/sce_24/ee/lib/libkernl.a)
# per-function sizes, ours vs reference
nm -S --size-sort -t d $T/ref303/devvif0.o ee/lib/devvif0.o
```

Note `/usr/local/sce_24/ee/lib/libdev.a` has no `erxexport.o` / `libdev_entry.o`
members; only 3.0.3 ships them.

---

## Verdict

Two of the three `devvif0.c` functions that were claimed
"instruction-identical" are semantically wrong, `filestub.c` has a
missing-RPC bug and a buffer overflow, and `iSetTimerAlarm.c` reverses an
API that is not a syscall at all. The devvu0 work is solid — `Pause`'s
jump table, the Cnd struct layout and the COP2 register sets all check out
byte-for-byte. `devvif0.c:sceDevVif0GetCnd` is also exactly right.

Several header comments and the `Makefile` comment state provenance that
the objects contradict; those should be corrected even where the code is
fine, because they will mislead the next pass.

---

## A. Functional bugs

### A1. `sceDevVif0Pause` tests the wrong mode value

`ee/src/lib/dev/devvif0.c:57`

Reference `devvif0.o` (identical in 2.4 and 3.0.3), `sceDevVif0Pause` @0x28:

```
  40:	24030001 	li	v1,1          <- v1 = 1, never reassigned on the path below
  44:	14430003 	bne	v0,v1,54      ; sync result != 1
  4c:	1000000c 	b	80
  50:	0000102d 	move	v0,zero       ; sync in {0,1} -> return 0
  54:	16000003 	bnez	s0,64         ; s0 = mode
  58:	3c021000 	lui	v0,0x1000       (delay slot, executed)
  5c:	10000005 	b	74
  60:	24030002 	li	v1,2          ; mode == 0 -> FBRST = 2
  64:	16030006 	bne	s0,v1,80      ; <-- v1 is STILL 1 here
  68:	24020001 	li	v0,1
  6c:	3c021000 	lui	v0,0x1000
  70:	24030004 	li	v1,4          ; mode == 1 -> FBRST = 4
  74:	34423810 	ori	v0,v0,0x3810
  78:	ac430000 	sw	v1,0(v0)
```

0x64 is reachable only via the branch at 0x54, whose delay slot is 0x58
(`lui`). 0x60 (`li v1,2`) is never executed on that path, so `v1 == 1` and
the test is `mode == 1`.

The reconstruction writes:

```c
if (mode == 0)      *VIF0_FBRST = 2;
else if (mode == 2) *VIF0_FBRST = 4;
```

Confirmed in our object at 0xb8: `bne s0,v0,d4` with `v0 = 2` from the
delay slot at 0xa8.

**Effect:** `sceDevVif0Pause(1)` becomes a no-op that still returns 1, and
`sceDevVif0Pause(2)` writes `FBRST=4` where the original writes nothing.

**Fix:** `else if (mode == 1)`.

### A2. `sceDevVif0PutFifo` — wrong mask AND inverted polarity

`ee/src/lib/dev/devvif0.c:113`

Reference `sceDevVif0PutFifo` @0x2d0:

```
 2e8:	3c091000 	lui	t1,0x1000     <- mask = 0x10000000 (no ori follows)
 2ec:	34a54000 	ori	a1,a1,0x4000  <- a1 = 0x10004000, the FIFO *address*
 2f8:	8cc20000 	lw	v0,0(a2)      ; VIF0_STAT
 2fc:	00491024 	and	v0,v0,t1
 300:	50400003 	beqzl	v0,310        ; branch-likely
 304:	78820000 	lq	v0,0(a0)        (delay slot: taken-only)
 308:	03e00008 	jr	ra              ; NOT taken -> return i
 30c:	00e0102d 	move	v0,a3
 310:	...loop body, sq v0,0(a1)...
```

`beqzl` taken (mask result == 0) continues the transfer; not taken (bit
set) returns. So the loop condition is **"while `(STAT & 0x10000000) == 0`"**
— keep pushing while the FIFO is *not* full.

The reconstruction has:

```c
if ((*VIF0_STAT & 0x10004000) == 0)
        break;
```

Both the constant and the sense are wrong. The constant is the giveaway:
`0x10004000` is `VIF0_FIFO`'s address, and gcc CSEs it — in our object the
same register `v1` serves as both the AND mask and the `sq` store address
(0x31c `and v0,v0,v1` / 0x334 `sq v0,0(v1)`). That cannot be what the
original meant.

**Effect:** returns 0 immediately when the FIFO is idle, and busy-writes
into a full FIFO. The function never does anything useful.

**Fix:**

```c
if ((*VIF0_STAT & 0x10000000) != 0)
        break;
```

Worth cross-checking `devvif1.o`'s `sceDevVif1PutFifo` (also 92 bytes) and
`devgif.o`'s `sceDevGifPutFifo` (also 92 bytes) when those get written —
they are almost certainly the same shape.

### A3. `sceIoctl` never issues an RPC

`ee/src/lib/kernl/filestub.c:280`

```c
int sceIoctl(int fd, int cmd, int *arg)
{
        ...
        if (cmd == 1) { ...; return 0; }
        if (io->flag & FS_ASYNC)
                return 0;
        return *(uint32_t *)RecvBuf;      /* <- stale reply from a previous call */
}
```

There is no request marshalling and no `sceSifCallRpc` for `cmd != 1`. The
function returns whatever the last unrelated RPC left in `RecvBuf`. Either
the DRFP ioctl request was dropped during transcription, or the vintage
really only supports `cmd == 1` — in which case it should return an error
for everything else rather than reading a stale buffer.

### A4. `sceOpen` writes past the end of `ReqBuf`

`ee/src/lib/kernl/filestub.c:139`

```c
static uint8_t ReqBuf[1024];
...
        ReqBuf[4] = path[0];
        n = 1;
        while (n < 1024) {
                ReqBuf[4 + n] = path[n];        /* n up to 1023 -> index 1027 */
                ...
        }
}
if (n == 1024) {
        ReqBuf[1027] = 0;                       /* 4 bytes past the array */
        n = 1023;
}
...
r = sceSifCallRpc(&FsClient, FS_OPEN, 0, ReqBuf, n + 5, ...);   /* up to 1028 */
```

`nm ee/lib/filestub.o` puts `ReqBuf` at bss+0x000 and `RecvBuf` at
bss+0x400, i.e. immediately after. A path of ~1020 characters corrupts the
RPC reply word that `sceOpen` then reads back. `sceOpen` is the only
function that offsets the path by 4 (for the flag word), so `_sceCallCode`
is not affected.

**Fix:** clamp the path to `1024 - 5` bytes, or size `ReqBuf` to hold the
flag word plus a full path.

Lesser issue in the same area: when `path[0] == 0`, `n` stays 0 and
`ReqBuf[4]` is never written, so a 1-byte stale payload is sent. Same
pattern in `_sceCallCode` (`filestub.c:294`).

### A5. `iSetTimerAlarm` is not a syscall — the whole file is wrong

`ee/src/lib/kernl/iSetTimerAlarm.c`

The reconstruction is:

```c
int iSetTimerAlarm(int tid, int64_t clock, int64_t handler, int64_t param)
{ return _fs_sc4(-30, tid, clock, handler, param); }
```

Evidence against:

1. `libkernl.a(timeralarm.o)` **defines** `iSetTimerAlarm` at 0x1e0 as a
   ~240-byte C function, next to `SetTimerAlarm` (0xb0),
   `ReleaseTimerAlarm` (0x2d0), `iReleaseTimerAlarm` (0x378), `_InitAlarm`
   (0x0) and static `AlarmHandler` (0x50). Its undefined refs are
   `AllocTimerCounter`, `FreeTimerCounter`, `SetTimerHandler`,
   `StartTimerCounter` and the `i` variants, plus `DIntr`/`EIntr`. It walks
   an alarm list; it is not a syscall stub.

2. `klib.o` — the authoritative syscall-stub table — contains **no**
   `li v1,30` (`2403001e`) and no `li v1,-30` (`2403ffe2`) anywhere, and no
   `SetTimerAlarm`/`iSetTimerAlarm` symbol at all. It has only
   `SetAlarm` (0x1a0), `ReleaseAlarm` (0x1b0), `iSetAlarm` (0x200),
   `iReleaseAlarm` (0x210) — a different API.

3. The prologue takes three arguments (`a0`->s5, `a1`->s3, `a2`->s4),
   matching the tree's own declaration at `ee/include/eekernel.h:345`:
   ```c
   int iSetTimerAlarm(uint64_t ulClock,
                      uint64_t (*cbHandler)(int, uint64_t, uint64_t, void *, void *),
                      void *arg);
   ```
   not the 4-arg `(tid, clock, handler, param)` in the new file.

4. Passing `int64_t` through `_fs_sc4(int, int, int, int, int)` truncates
   each argument to 32 bits regardless.

The conflicting prototype went undetected because
`ee/src/lib/kernl/libkernl.h` includes only `<stdint.h>`, never
`<eekernel.h>`, so the compiler never saw both declarations. Consider
making the kernl sources include `eekernel.h` so this class of error is
caught at build time.

Also: the file's stated rule "the interrupt-context table is the thread
table shifted: `-(n+1)`" does not generalise. `klib.o` disassembles as
`SetAlarm = 252` / `iSetAlarm = -254` and `ReleaseAlarm = 253` /
`iReleaseAlarm = -255`. The rule happens to hold for
`WakeupThread 51 / _iWakeupThread -52`, which is directly verifiable, but
it is not a law.

**Recommendation:** drop `iSetTimerAlarm.c` and remove it from
`KERNLFUNCS` until `timeralarm.o` is reversed as a unit
(`_InitAlarm`, `AlarmHandler`, `SetTimerAlarm`, `iSetTimerAlarm`,
`ReleaseTimerAlarm`, `iReleaseTimerAlarm`).

### A6. `iWakeupThread` has `_iWakeupThread`'s body

`ee/src/lib/kernl/iWakeupThread.c`

The bare `li v1,-52; syscall` stub is named **`_iWakeupThread`** in
`klib.o` @0x360:

```
 360:	2403ffcc 	li	v1,-52
 364:	0000000c 	syscall
 368:	03e00008 	jr	ra
```

`iWakeupThread` (no underscore) is a separate 152-byte wrapper in
`thread.o` @0x1c8, present in **both** 2.4 and 3.0.3:

```
 1d4:	2403ffd1 	li	v1,-47        ; iGetThreadId
 1d8:	0000000c 	syscall
 1dc:	0040802d 	move	s0,v0
 1e0:	12040005 	beq	s0,a0,1f8     ; waking ourselves?
 1e8:	0c000000 	jal	0 <topThread>   ; no -> the _iWakeupThread path
```

So the current file exports the raw syscall under the wrapper's name. Code
that calls `iWakeupThread` on the current thread from an interrupt handler
will behave differently from the SDK. `sifrpc.o` references
`iWakeupThread` in both versions, so this matters.

The file comment — "the SDK ships no object defining it; 3.0.3's sifrpc.o
only references it" — is false; `thread.o` defines it in 2.4 and 3.0.3.

**Recommendation:** rename this to `_iWakeupThread` (the syscall stub is
correct as written and directly verified), and reverse `iWakeupThread`
from `thread.o` separately.

Minor: the `FREESCE_SKY_STUBS` variant returns `-1`, while the sibling
`WakeupThread.c` sky stub returns `0`. Pick one.

### A7. `sceDevVu0CheckBusy` should be static

`ee/src/lib/dev/devvu0.c:30`

`nm` reports it as `t` (local) in both `ref303/devvu0.o` and
`ref24/devvu0.o`, and it is absent from the erx export table. The
reconstruction declares it `int sceDevVu0CheckBusy(void)`, exporting `T`.
It is used by `devvu1.o` only as its own private `sceVuCheckBusy`, so
nothing outside the object needs it. Make it `static`.

### A8. `libdev.a` cannot be linked through its own entry point

`libdev_entry.s` lists all 4 reserved + 65 named entries, but only
`devvif0.o` and `devvu0.o` exist. Any program that calls
`sceDevGetErxEntries` pulls in `libdev_erxexport.o` -> `libdev_entry.o` and
fails. Verified:

```sh
printf 'extern void *sceDevGetErxEntries(void);\nvoid *x(void){return sceDevGetErxEntries();}\nvoid _start(void){x();}\n' > /tmp/t.c
/usr/local/ps2dev/ee/bin/mips64r5900el-ps2-elf-gcc -O2 -G0 -nostdlib -I ee/include /tmp/t.c ee/lib/libdev.a -o /tmp/t.elf
# -> ~50 "undefined reference to `sceDevVu1Continue'" etc.
```

`issues.txt` #4 claims "RESOLVED ... libdev.a builds with both toolchains
and links the diag tests". That is only true for links that never touch
the erx path. Either downgrade #4 to partial, or keep `libdev_entry.o` /
`libdev_erxexport.o` out of the archive until the remaining members exist.

### A9. `devfont.h`'s prototypes do not exist

`ee/include/devfont.h` declares `sceDevFontDefault`, `sceDevFontIdle`,
`sceDevFontSetColor`. None of these appear anywhere in the reference.
`nm ref303/devfont.o` gives exactly:

```
sceDevConsAttribute ClearBox Clear Close Draw DrawS Frame Get Init
Locate Message Move Open Printf Put Ref Rollup SetColor      (18 functions)
sceDevFont                                                   (1 symbol @0x17a0)
```

which is precisely what `libdev_entry.s` already exports. So:

- the three `sceDevFont*` names are invented and should be deleted;
- there is no header declaring the `sceDevCons*` API at all, so
  `libdev.h` does not in fact cover libdev. A `devcons.h` is missing.

### A10. `kprintf.c:itof()` is dead code

The only `jal` targets in `ee/lib/kprintf.o` are `kputchar`, `ftoi`,
`printfloat`, `_printf` and `kprintf`. `itof` (216 bytes) is never called.
SDK 2.4's `kprintf.o` has no such function — its `printfloat` is 360 bytes
against our `printfloat` (308) + `itof` (216) = 524. Either `printfloat`
is supposed to call it and the call site was lost, or it should be
deleted.

---

## B. Comments that contradict the objects

These do not change behaviour but will mislead the next reader.

### B1. `Makefile`, libdev section

> "devvu0.o differs by one scheduling nuance"

No. `sceDevVu0GetCnd` is **224 bytes with zero `sqc2` instructions** in 2.4
and **364 bytes with 32 `sqc2`** in 3.0.3 — 2.4's GetCnd does not dump the
vf registers at all, it only writes the control block at struct offsets
512..567. That is a functional change, not scheduling. (`PutCnd` is 364
bytes with 32 `lqc2` in both.)

Since `ee/src/lib/dev/devvu0.c` reconstructs the 3.0.3 shape, the comment
should say so and note that 2.4 is a different function.

### B2. `devvif0.c` header comment

> "The reconstruction is instruction-identical modulo that one adjacent
> sw/jr transposition."

Per-function sizes, reference vs ours:

| function | ref | ours | note |
|---|---|---|---|
| `Reset`    | 36  | 40  | delay-slot store, as documented |
| `PutErr`   | 32  | 36  | delay-slot store, as documented |
| `GetErr`   | 16  | 20  | delay-slot load, as documented |
| `Continue` | 60  | 60  | byte-identical |
| `Sync`     | 80  | 80  | byte-identical |
| `Pause`    | 104 | 108 | **semantic difference, A1** |
| `GetCnd`   | 384 | 388 | scheduling only, mapping verified correct |
| `PutFifo`  | 92  | 88  | **semantic difference, A2** |

The delay-slot caveat explains 12 of the 28 bytes; the rest is not
transposition.

### B3. `kprintf.c` header comment

> "Reconstructed from the TOOL diag corpus (gstext.elf ...: _printf 840B,
> kprintf 72B, scePrintf 112B)."

The object produced is `_printf` 1548 / `kprintf` 56 / `scePrintf` 96,
which matches SDK **2.4**'s `kprintf.o` (1516 / 56 / 96), not the sizes
claimed. Other 2.4 divergences worth recording:

- 2.4 has `_printf` **global** (`T`); ours is `static`.
- 2.4 names the line buffer `linebuf`; ours is `buf`.
- 2.4 keeps `count` in `.data` (offset 0, with `_putchar` at 4); ours has
  `_putchar` in `.data` and `count` in `.bss`.
- 2.4 function order is kputchar, deci2Putchar, serialPutchar, ftoi,
  printfloat, _printf, kprintf, scePrintf; ours swaps
  serialPutchar/deci2Putchar and inserts `itof` (see A10).

### B4. `devvu0.c` header comment

> "status/mac/clipping/r/i/q -- COP2 reg 19 is skipped"

`GetCnd` reads 16,17,18,20,21,22 (skips 19); `PutCnd` writes
16,18,20,21,22 (skips **17 and** 19). The code does the right thing; the
comment understates it.

---

## C. Verified correct

Recording these so a second pass does not re-derive them.

**`devvu0.c`**

- `sceDevVu0CheckBusy`, `sceDevVu0Reset`, `sceDevVu0Sync` are
  byte-identical to `ref303/devvu0.o`.
- `sceDevVu0Pause`'s 5-way switch matches, including the jump table. The
  reference `.rodata` is 20 bytes with 5 `R_MIPS_32 .text` relocs and
  contents `78 7c 7c 78 6c`, i.e. case 0 -> 0x78 (`li s0,1`, return 1),
  cases 1,2 -> 0x7c (return 0), case 3 -> 0x78 (return 1), case 4 -> 0x6c
  (set ctrl bit 0, return 1). Our object emits the same 20-byte table.
  The "case 0 returns 1" oddity is genuine.
- `sceDevVu0Continue`'s `r > 0 && r < 4` is correct (ref uses
  `slti v1,4` + `blez v1`); ours compiles to `(unsigned)(r-1) < 3`, which
  is equivalent. 80 vs 68 bytes, codegen only.
- `sceDevVu0Cnd` layout confirmed from `ref24/devvu0.o` @0x1c0, which
  writes `sw` at 512,516,520,524,528,532 and `sh` at 538..566 — i.e.
  `uint128_t vf[32]` (0..511), `status/mac/clipping/r/i/q` (512..535),
  `uint16_t vi[16]` (536..567). Header matches.
- `cfc2.ni` / `ctc2.ni` encodings byte-match the reference
  (`4842e800`, `48c2e000`, ...), so the cpp-stringised asm macros are right.

**`devvif0.c`**

- `sceDevVif0Sync` and `sceDevVif0Continue` are byte-identical.
- `sceDevVif0GetCnd` is correct. Same 18 register addresses in both
  objects (0x3800, 3820, 3830, 3840, 3850, 3860, 3870, 3880, 3890, 38d0,
  3900, 3910, 3920, 3930, 3940, 3950, 3960, 3970) and the same struct
  offsets: `sw` at 0..31 (row/col), 32 (MASK), 36 (CODE), 40 (STAT);
  `sh` at 44 (ITOP), 46 (ITOPS), 48 (MARK), 50 (NUM); `sb` at 52 (ERR),
  53/54 (`CYCLE` and `CYCLE>>8` — the reference has an explicit
  `srl s2,s4,0x8`), 55 (MODE). The `>= 2` early-out and the pre-Sync
  `CYCLE` read both match.

**`libdev_entry.s`**

- The export order matches the reference `.erx.lib` relocation order
  exactly, all 4 reserved slots + 65 named entries + terminator.

**`libdev_erxexport.c`**

- Matches `erxexport.o`: one global `sceDevGetErxEntries`, one undefined
  `_sceDev_entry`, `lui/jr/addiu`. (Object name differs —
  `libdev_erxexport.o` vs the SDK's `erxexport.o` — consistent with how
  libvu0 is handled in this tree.)

**`iWakeupThread` syscall number**

- `-52` is directly confirmed by `klib.o` @0x360. Only the symbol name is
  wrong (A6).

---

## D. Suggested disposition

| item | action |
|---|---|
| A1, A2 | fix; both are one-line changes with reference evidence |
| A3, A4 | fix `filestub.c`; A4 is a memory-corruption bug |
| A5 | delete `iSetTimerAlarm.c`, drop from `KERNLFUNCS` |
| A6 | rename to `_iWakeupThread.c`; reverse the real wrapper later |
| A7, A10 | trivial cleanups |
| A8, A9 | leave as scoped TODOs; they need devgif/devvif1/devvu1/devfont |
| B1-B4 | correct the comments even where code is fine |

Also worth adding `#include <eekernel.h>` to the kernl sources (or to
`libkernl.h`) so prototype mismatches like A5 fail the build.

Stray file in the tree: `.issues.txt.swp`.
