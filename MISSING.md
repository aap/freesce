# freesce — headers vs the SDK originals

Status as of 2026-08-13: **nothing is missing.**  Every macro, typedef,
struct, function prototype and register accessor that the SDK's `eetypes.h`,
`eeregs.h`, `eestruct.h` and `eekernel.h` declare is present in `ee/include/`,
and every value has been checked against the original rather than assumed.

## How that is checked

Both header sets compile on the host with plain gcc — x86-64 `long` is 64
bits, so the SDK's `u_long` is the right width there.  `eekernel.h` is
stubbed out on the SDK side (`#include <sys/types.h>` plus the `mode(TI)`
typedefs) to dodge its EE inline asm.  Three comparisons, all run against
the real SDK headers:

| what | how | result |
|---|---|---|
| 951 constants | print `(unsigned long long)(NAME)` for every name both define, diff | 3 deliberate differences, below |
| 120 structs, 616 fields | zero the struct, set one field to `~0u`, hexdump, diff | identical |
| 46 `SCE_GS_SET_*` + 37 VIFcode macros | invoke with symbolic/concrete arguments, diff | identical |

A name-level diff of both header sets reports 0 missing in all four headers.

## Deliberate differences

Three, each because the SDK contradicts itself or the hardware.

1. **Masks that reach bit 31 are unsigned here.**  The SDK's `(0x01 << 31)`
   is a signed `int`, so it sign-extends to `0xffffffff80000000` as soon as
   it is widened to 64 bits.  Identical in 32-bit use, which is all the SDK
   ever does with them.  13 macros: `D_CHCR_TAG_M`, `D_MADR_SPR_M`,
   `D_TADR_SPR_M`, `D_ASR0_SPR_M`, `D_ASR1_SPR_M`, `D_PCR_PCE_M`,
   `GS_CSR_ID_M`, `GIF_TAG0_tag_M`, `GIF_TAG1_NREG_M`, `IPU_CMD_CODE_M` and
   friends.

2. **`GS_FOG_F_M` is `((uint64_t)0xff << 56)`, not `(0xff << 56)`.**  The SDK
   shifts a plain `int` by 56, which is undefined behaviour and evaluates to
   0 — the macro is simply broken there.  Its own `SCE_GS_SET_FOG` casts to
   `u_long` first and is correct.

3. **`VIF_ITOP_ITOP_M` and `VIF_ITOPS_ITOPS_M` are ten bits, not nine.**  The
   SDK writes `(0x1ff<<0)` in the mask but `:10` in `tVIF_ITOP`.  Ten is
   right: ITOP addresses VU1's 1024 quadwords, and the neighbouring
   `BASE`/`OFST`/`TOPS` are all ten bits in the SDK too.

Plus the pre-existing, cosmetic ones:

- `VIF0_STAT` has no `VGW` or `DBF`.  VIF0 does not feed the GIF and has no
  double buffer; the SDK has no macros for them either, and its `tVIF0_STAT`
  leaves both bits as padding.  (An earlier freesce revision had invented
  them by copying VIF1's layout.)
- `libgraph.h` normalises two SDK typos: `SCE_GS_GHLIGHT2` →
  `SCE_GS_HILIGHT2`, `SCE_GS_NEAREST_MIPMAP_LENEAR` →
  `SCE_GS_NEAREST_MIPMAP_LINEAR`.  Values unchanged.  The SDK also spells
  `ER0` as `ERO` inside `tVIF0_STAT` while its macro says `ER0`; we use
  `ER0` in both.
- `libgraph.h` declares `sceGszbufaddr`, which the SDK object exports but its
  header never declares.
- `eestruct.h` adds `SCE_GIF_PACKED_NOP` (0x0f).
- The `extern __inline__` helpers carry `__attribute__((gnu_inline))`, needed
  to keep gnu89 semantics under a C99-or-later compiler.

## Added 2026-08-15, to build librw

`stdint.h` (new — the SDK has none, and neither does any gcc old enough to
target the EE the way Sony did).  `#include_next` on a toolchain that ships
its own (`__STDC_VERSION__ >= C99 || __GNUC__ >= 4`, i.e. ps2dev), a full
fallback otherwise (ee-gcc 2.9, SCE ee-gcc 3.2).  `eetypes.h` now includes it
rather than repeating the typedefs, so one place decides what `int32_t` is —
which is the point, since `long` is 64 bits under ee-gcc and 32 under
ps2dev's n32.  ee-gcc 2.9's own `<sys/types.h>` keeps its sized-type block
behind `#ifdef __MS_types__`, which is not defined for this target, so it
contributes nothing and there is no collision.  `eetypes.h` also now defines
`FREESCE_EETYPES` so a consumer can tell it from Sony's, and guards its
128-bit typedefs (`__uint128_t_defined`, `__u_long128_defined`) — under gcc
2.9, which is C89, a duplicate typedef is an error rather than the courtesy
C11 made it.

`sifdev.h`, `sifrpc.h` (new).  `sifdev.h` has one deliberate difference: the
SDK's `long sceLseek64(int, long, int)` is `int64_t` here, the same type under
that toolchain and the intended one everywhere else.  Not carried over from
it: the `SCE_STDIO_E*` block and `sceStdioConvertError()`, which need an
error-encoding header freesce does not have yet.

`eeregs.h` now includes `<eekernel.h>`, which the SDK's does too — code
relies on it.  librw's `ps2device.cpp` reaches `DI`/`EI`, `FlushCache`,
`AddIntcHandler` and the `INTC_*`/`DMAC_*` channel numbers through
`<libdma.h>` → `<eeregs.h>` alone, and compiles against the stock SDK for
exactly that reason.

## libkernl, 2026-08-15

The interrupt, DMAC and GS-CRTC entries librw needs, taking libkernl from the
8 crt0-support objects to 41.  Added: `DIntr`/`EIntr`;
`{,i}{Enable,Disable}{Intc,Dmac}` and the raw `_`-prefixed calls behind them;
`Add/Remove{Intc,Dmac}Handler` and the `2` forms; `SetGsCrt`, `GsPutIMR`,
`GsGetIMR`, `iGsPutIMR`, `SetVSyncFlag`; `VSync`, `VSync2`; `SyncDCache`,
`iSyncDCache`.

All 19 syscall numbers were read out of SCE's `libkernl.a` rather than
guessed, and verified against it after the fact — `li $v1,N; syscall` for the
same N in every case, byte-identical code for the thin wrappers.  Worth
recording that the interrupt-context calls use *negative* numbers on their
own (`_iEnableIntc` is -26 where `_EnableIntc` is 20), not the negation of
the thread-context one.

`DIntr` loops: `di` does not take effect until the pipeline drains, so it
re-reads `Status.EIE` after a `sync.p` and retries until the bit is actually
clear.  SCE does the same; without it a caller can return from `DIntr` with
interrupts still live.  The `Enable*`/`Disable*` wrappers bracket the kernel
call in `DIntr`/`EIntr` and restore the previous state rather than assuming
it, again following `intr.o`.  `VSync` is not a syscall at all — it clears
INTC_STAT bit 2 (VBLANK_START), spins until it sets, and clears it again.

### One deliberate simplification

`SyncDCache(start, end)` flushes the whole data cache instead of walking the
range.  SCE's `cache.o` steps 64 bytes at a time and, for each of the two
ways, loads the tag (`cache 0x10`/DXLTG), masks it with `0xfffff000`, checks
it against the range and writes the line back only on a hit
(`cache 0x14`/DXWBIN).  A full flush is a superset of the requested range —
correct, and slower in proportion to how little of the cache the caller cared
about.  Worth doing exactly if it ever shows up in a profile; not worth
guessing at.

### SKY stubs

`FREESCE_SKY_STUBS` matters more here than elsewhere, because two of these
would hang the simulator rather than merely misbehave:

- `VSync`/`VSync2` return immediately.  Nothing raises VBLANK_START in the
  simulator, so the poll loop would never end.
- `DIntr`/`EIntr` are no-ops returning 0 ("interrupts were off"), so the
  callers that restore state do nothing.  This follows the reasoning already
  in `EnableInt.c`: `ei` on SKY raises a spurious interrupt that lands in the
  fake monitor ROM.
- `SetVSyncFlag` sets both flags immediately, so `VSync2` never waits on a
  flag nothing will ever set.
- The handler-registration and GS-IMR calls are no-ops returning 0.

### The newlib backend (second pass)

newlib builds fine for this target but has no `sys/` port, so the ten
bare-metal entries it expects were missing.  That layer is not newlib's:
SCE keeps it in libkernl's `glue.o`, and freesce now does too — `sbrk`,
`read`, `write`, `open`, `close`, `lseek`, `fstat`, `stat`, `unlink`,
`ioctl`, `isatty`, `getpid`, `kill`, `sceResetttyinit`, plus `EndOfHeap`
(syscall 62) and the two SIF DMA syscalls (`sceSifSetDma` 119,
`sceSifDmaStat` 118).  libkernl is 56 members now.

Two things worth knowing about the shape of it, both taken from SCE's
`glue.o` rather than invented:

- **There is no file system behind the newlib backend.**  `open`, `stat`
  and `unlink` set `EIO` and fail; `close` and `lseek` return -1 without
  touching errno.  Files come from the `sceOpen()` family in libdev, which
  applications call directly (librw's `ps2file.cpp` does exactly that).
  The backend exists so `malloc` and `printf` work, nothing more.
- **stdio goes to the TTY**, not to a file: `write` takes fd 1 and 2,
  `read` takes fd 0, and the first of either calls `sceTtyInit()`.  That
  is why `read`/`write`/`sceResetttyinit` are one object here and not
  three — they share the "already opened" flag, as SCE's do.

`fstat` differs from SCE's in one harmless way: SCE writes `st_mode` and
one other word and leaves the rest of the caller's struct alone, freesce
zeroes the whole thing first.  Same answer, no uninitialised fields.

### Still missing after this pass

15 symbols, all of them the SIF stack, needed by freesce's own libpad,
libcdvd and libgraph as much as by any application:

| symbols | SCE object | size |
|---|---|---|
| `sceTtyInit/Read/Write` | `tty.o` → `deci2.o` → `Deci2Call` (syscall 124) | 1.4K + 0.6K |
| `sceOpen sceClose sceRead sceWrite sceLseek` (+27 more) | `filestub.o` | 16K |
| `sceSifInitRpc sceSifBindRpc sceSifCallRpc` | `sifrpc.o` | 4.3K |
| `sceSifAddCmdHandler sceSifRemoveCmdHandler` | `sifcmd.o` | 2K |
| `sceSifLoadModule` | `eeloadfile.o` | 3.4K |
| `scePrintf` | `kprintf2.o` | 5.4K |

`tty.o` is the cheapest and unlocks `printf` on hardware; it needs
`deci2.o`, which is a thin dispatcher over one syscall.  A `<sif.h>` is
owed too — libpad currently reaches for the SDK's (or ps2sdk's
`sifdma.h`) to get `sceSifDmaData`.

Unrelated fix in the same pass: `Exit.c`'s SKY halt was spelled
`break 0xffff0`, which ee-gcc 2.9's assembler takes but binutils 15 rejects —
it wants the two 10-bit halves the instruction actually has. Now
`break 0x3ff,0x3f0`, which both accept and which assembles to the same word
(`0x03fffc0d`) under either. This was breaking the default `make`; the
same fix went into libkernl/ExitThread.c's SKY halt.

## Not in the SDK's eeregs.h either

The SIF, INTC and scratchpad registers.  The SDK header does not describe
them, so neither do we; they would be an addition rather than a gap.

## Remaining cleanup

`ee/include/eestruct.h` is still hand-maintained, while `ee/include/eeregs.h` is
generated from `regs/ee.regs` by `tools/genregs.py`.  Converting it needs a
GS mode in the generator: register numbers, the `SCE_GS_SET_*` packers,
64-bit-bitfield structs and the `GS_<REG>_<FIELD>_{M,O}` macros all derive
from one field table, with raw passthrough for the GIFtag section, the
VIFcodes and the DISPLAY macros that bake in the CRTC origin.  Everything in
it is verified, so this is maintenance value, not a fix.
