# freesce docs

This branch holds freesce's meta-information: reconstruction trackers,
methodology notes, findings logs, and review writeups. None of it is
specific to one SDK vintage, so it lives here once instead of being
duplicated (and drifting) across `sdk-1.0`, `sdk-2.0`, `sdk-2.4` and
`sdk-3.0.3`.

The source itself lives on those four branches — see the top-level
`README.md` there for build instructions. A convenient way to have both
open at once is a second worktree:

```
git worktree add ../freesce-docs docs
```

## Branches

| branch | libkernl | libgraph/dma/pc/pad | libcdvd | libvu0 |
|---|---|---|---|---|
| `sdk-1.0` | done | not started (currently 3.0.3-shaped, needs backport) | doesn't exist at 1.0 | not started |
| `sdk-2.0` | done | not started (ditto) | deferred (2.0 ships a structurally different monolithic `eecdvd.o`) | not started |
| `sdk-2.4` | not started (Milestone 2, roadmapped) | not started (small delta from 3.0.3 — most members hash-identical) | not started | not started |
| `sdk-3.0.3` | Milestone 2+3 still owed | done | done | not started |

**Current priority (2026-08-24): `sdk-2.4`.** The goal is one branch
that's a fairly complete, working SDK vintage against freesce's own
compiler — meet in the middle by evolving libkernl forward from 2.0
and the other libraries backward from 3.0.3, both already-done
starting points one hop away from 2.4. `sdk-2.4` branches directly off
`sdk-3.0.3`'s tip rather than off `sdk-2.0`, since finishing `sdk-2.0`
first isn't on the critical path to it. `sdk-1.0` and a standalone
finished `sdk-2.0` are real goals but lower priority — later work, not
blocking.

See `LIBKERNL-PLAN.md`'s Milestone 2/3 sections for libkernl's part of
this; the graph/dma/pc/pad/cdvd backport work isn't tracked yet
because it hasn't started (see `../freesce` — main repo — commit
history around 2026-08-24 for how the vintage mapping was discovered).

## What's here

- `LIBKERNL-PLAN.md` — the libkernl reconstruction tracker: per-member
  status, work order, detailed RESULTS writeups.
- `issues.txt` / `SKY-ISSUES.md` — findings logs (freesce-as-SDK bugs, and
  SKY-simulator-vs-hardware deviations), same `S#`/`#` numbering scheme.
- `REVERSING.md` — the accumulated RE method: idioms, traps, the rules that
  came out of real mistakes.
- `MISSING.md` — header completeness tracking vs the SDK originals.
- `REVIEW-NOTES.md`, `claude_review.txt`, `notes/` — session review and
  verification writeups.
- `old_ps2toolchain_bugs` — scratch notes, upstream links.
- `.hermes/plans/` — planning docs for the project as a whole.
