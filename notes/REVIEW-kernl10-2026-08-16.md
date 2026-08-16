# Review: VERIFY-kernl10-2026-08-16.md

> **Dated audit snapshot, not live status.** All findings below were
> applied the same day (fixes to `filestub.c`/`padstub.c`/`iopheap.c`,
> a Makefile build-rule fix for the default `make` target found in a
> follow-up pass, and a `.data`/`.bss` size gate added to
> `scripts/memberdiff.py`). Kept as a record of what was found and how
> it was verified. For current per-member status, see `../issues.txt`
> and `../LIBKERNL-PLAN.md`.

Verification pass on the claims in VERIFY-kernl10-2026-08-16.md (the 1.0
libkernl 5-member scoreboard). Reproduced `make kernl-check` and went
underneath it with raw hex disassembly and `readelf -s`/`readelf -S` on
both the DTL-S12000 oracle objects and freshly-rebuilt objects (990721,
same flags). Nothing here is inferred from SDK sources.

## Verdict

The 16/30 "byte-exact" function scoreboard itself checks out — every
function memberdiff.py reports EXACT is also **raw hex byte-identical**
(verified independently of the diff tool's normalization, see below).
The `get_dev` and `sceOpen` residuals are genuinely just branch-form /
scheduling deltas; the fd-multiply-with-no-mfhi bug (trap #1) is real
and correctly reproduced byte-for-byte in both ref and ours.

But the doc's other headline claim — **"every landed member's data
sections (.data/.rodata/.bss/.rel.data) are byte-exact"** — is false for
3 of the 5 members, and one of those mismatches is a real bug, not a
cosmetic one. `make kernl-check` never actually checks this; it only
diffs `.text`. The claim was asserted, not verified.

## A. `.bss` size mismatches (the real finding)

`readelf -S`/`readelf -s` on ref vs rebuilt objects, comparing total
`.bss` size and the last symbol's implied size (no symbol follows it in
either object, so `.bss` end minus symbol offset = true array size):

| member | last bss symbol | ref size | ours size | delta |
|---|---|---|---|---|
| eestub.o | (n/a) | 0x24c | 0x24c | exact |
| eeloadelf.o | (n/a) | 0x130 | 0x130 | exact |
| padstub.o | `_open_data` @0x80 | **8 B** | **40 B** | +32 B |
| iopheap.o | `_lih_data` @0xa0 | **260 B** | **264 B** | +4 B |
| filestub.o | `_write_data` @0x210 | **36 B** | **24 B** | **-12 B** |

### filestub.o — genuine bug, and trap #5 is wrong

VERIFY's trap #5 says: *"fs_write copies up to 16 bytes into
`_write_data` at +20 although the buffer is only 24B in the bss — 1.0's
own buffer overflow, reproduced (documented in the source comment)."*

This is backwards. The reference object reserves **36 bytes** for
`_write_data` (bss ends at 0x234, symbol starts at 0x210 with nothing
after it), and the reference's own RPC call uses `li $t0,36` as the send
size — the 16-byte pad region at +20 is inside the buffer, not past it.
There is no overflow in SCE's 1.0 code.

The bug is in `ee/src/lib/kernl/filestub.c:43`: `_write_data` is declared
`u_int[6]` (24 B) instead of the correct 36 B. That underdeclaration is
real in *our* rebuilt object too (`.bss` ends at 0x228, 12 bytes short of
the reference's 0x234), so `fs_write`'s copy loop
(`((u_char *)(_write_data + 5))[i] = p[i]` for `i < n <= 16`, filestub.c:200-202)
writes up to 12 bytes past the end of our own array, and the RPC call
(filestub.c:205) sends 12 bytes of whatever bss memory happens to follow
it. This is a live out-of-bounds write in the reconstruction, not a
faithfully-reproduced SCE bug.

I also checked: there is no comment anywhere in filestub.c documenting
an overflow (`grep -i overflow` = nothing). The "documented in the
source comment" claim doesn't correspond to anything in the file.

**Fix:** `static u_int _write_data[9];` (or equivalently keep 6 u_ints
and add `u_char pad[16]`/similar — 36 B total, matching the field layout
`[0]=fd [1]=pos [2]=buf [3]=size [4]=n [5..8]=16B copy area`).

Every other filestub buffer (`_open_data` 272B, `_close_data` 16B,
`_lseek_data` 32B, `_read_intr_data` 48B, `_read_data` 32B) checks out
exactly against its neighbor's offset, so this is an isolated slip, not
a pattern within the file.

### padstub.o / iopheap.o — oversized, not unsafe, but not byte-exact either

- `padstub.c:37`: `_open_data[10]` (40 B) only ever uses indices 0-1 (8
  B written, 8 B sent via `sceSifCallRpc(..., _open_data, 8, ...)`,
  padstub.c:67-75). Reference reserves exactly 8 B. Fix: `_open_data[2]`.
- `iopheap.c:37`: `_lih_data[264]`; the field comment itself says
  `[0..3]=dest [4..259]=path` = 260 B, and the reference agrees (260 B).
  Fix: `_lih_data[260]`.

Neither of these causes a functional bug (nothing touches the extra
bytes), but both falsify the "bss byte-exact" claim and both are
one-line fixes now that they're located.

## B. Spot-checks that held up

- **eestub.o's 9 EXACT functions, padstub.o's 4, iopheap.o's 2,
  filestub.o's 1**: re-verified by diffing raw instruction *encoding
  bytes* (not memberdiff.py's normalized mnemonic/operand text) between
  ref and a fresh rebuild. All genuinely byte-identical. See "harness
  caveat" below for why this check was worth doing separately.
- **`get_dev`** (eestub.o, 0.55 ratio, called "weakest" in the doc):
  traced both control-flow graphs by hand. Ref uses a plain `beq` +
  always-executed delay slot (wastes an `a3++` on the mismatch path
  since `a3` gets reloaded right after anyway); ours uses `bnel`
  (branch-likely) which annuls that slot on the taken path. Net effect
  is identical — same dev-table walk, same string compare, same
  advance-both-pointers-on-match logic — the 4-instruction gap is
  exactly the dead `a3++`/`a2++` the ref's branch form doesn't avoid.
  Structural, not semantic.
- **Trap #1 (fd multiply-by-36-with-no-mfhi bug)**: confirmed present
  and byte-identical in both objects — `lui v1,0x38e3` / `mult
  v0,v0,v1` / `sra v0,v0,0x2` with no `mfhi` between mult and sra in
  either object. Real bug, correctly reproduced.

## C. Harness caveat worth fixing

`scripts/memberdiff.py`'s `norm()` (line 60) replaces any run of 3+ hex
digits in a non-branch operand with a single token `I`, to absorb
layout-relative address literals. Side effect: two *different* immediate
constants of 3+ hex digits normalize identically:

```
>>> norm([('ori', '$a1,$a1,0x4000')])
[('ori', '$a1,$a1,0xI')]
>>> norm([('ori', '$a1,$a1,0x0000')])
[('ori', '$a1,$a1,0xI')]
```

That's exactly the shape of bug the sibling review found in the other
(TOOL-vintage) filestub.c on 2026-08-16 — a wrong bitmask constant. It
did not produce a false EXACT verdict in this batch (checked above by
comparing raw encoding bytes for every EXACT-flagged function), but nothing
in the harness itself would catch it if it did, and the remaining
members (`sifcmd.o`, `sifrpc.o`, `klib.o`) are much larger and full of
fno/mask constants. Suggest normalizing only operands that come with a
relocation record (the actual "layout-relative" case) and leaving
literal immediates alone.

Separately: `make kernl-check` only diffs `.text`. The scoreboard's
"data sections byte-exact" line is not something the harness checks at
all — it's asserted in the writeup. Worth adding a `.data`/`.bss` size +
symbol-offset check to `memberdiff.py` (or a small wrapper) so this
class of bug fails the gate automatically instead of needing a manual
`readelf -S` pass.

## D. Disposition

| item | action |
|---|---|
| `filestub.c` `_write_data[6]` → `[9]` | fix — real OOB write, and corrects a wrong "SCE bug" claim |
| `padstub.c` `_open_data[10]` → `[2]` | fix — cosmetic but simple |
| `iopheap.c` `_lih_data[264]` → `[260]` | fix — cosmetic but simple |
| VERIFY-kernl10-2026-08-16.md trap #5 | delete/correct — the overflow claim is backwards |
| VERIFY-kernl10-2026-08-16.md "data sections... byte-exact" | correct to reflect the 3 mismatches above |
| memberdiff.py `norm()` immediate-masking | tighten before relying on it for the bigger members |
| `make kernl-check` | extend to check `.data`/`.bss` size, not just `.text` |
