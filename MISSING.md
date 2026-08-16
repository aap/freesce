# freesce — headers vs the SDK originals

## Current status (2026-08-16)

**Nothing is missing.** Every macro, typedef, struct, function prototype
and register accessor that the SDK's `eetypes.h`, `eeregs.h`, `eestruct.h`
and `eekernel.h` declare is present in `ee/include/`, and every value has
been checked against the original rather than assumed. First verified
2026-08-13; `stdint.h`, `sifdev.h` and `sifrpc.h` were added 2026-08-15 to
build librw (see "History" below) without changing this.

**Scope:** this file covers headers only. It does not track which
*library object code* is implemented — e.g. whether `libkernl.a`'s
`sifrpc.o` or `filestub.o` exist yet. For that, see `issues.txt` and
`LIBKERNL-PLAN.md`.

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

## History

Dated additions, kept for provenance. None of this is a to-do list —
current gaps are tracked in `issues.txt`/`LIBKERNL-PLAN.md`, not here.

### 2026-08-15 — stdint.h, sifdev.h, sifrpc.h, to build librw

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
