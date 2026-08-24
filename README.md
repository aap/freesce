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
