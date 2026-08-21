# 2.4-forward reference sources

Not built by the default toolchain and not in `VPATH`. Two groups:

`VSync2.c` implements a name glue.c's 2.0 reconstruction now also
exports (landed 2026-08-21) -- confirmed WRONG for 2.0 specifically
(see its own header comment and LIBKERNL-PLAN.md's Milestone 1.5
glue.o RESULTS for the diff), kept as unverified reference for
whatever later vintage it actually matches.

The other 13 files implement functions that klib.c's 1.0
reconstruction also exports, but their behaviour is genuinely
later-SDK, not 1.0:

- `EnableIntc.c`, `DisableIntc.c`, `EnableDmac.c`, `DisableDmac.c` wrap
  the raw syscall with `DIntr()`/`EIntr()`; 1.0's klib.o does not (see
  `../../../../LIBKERNL-PLAN.md` and `../../../../issues.txt` #15-#18
  for the DIntr/EIntr-didn't-exist-yet finding these came from).
- `SyncDCache.c`, `iFlushCache.c`, `iSyncDCache.c` do real work beyond
  a syscall (or delegate to a different one).
- `iWakeupThread.c` has real ring-buffer logic and only falls back to
  the raw syscall on one path.
- `FlushCache.c` calls syscall 43 (0x2b); 1.0's klib.o has FlushCache
  at syscall slot 100 -- a genuine renumbering between SDK vintages,
  not a mistake in either file.

Kept here rather than deleted because they are presumably correct for
whatever later SDK vintage they were originally reversed from, and
will be wanted again for Milestone 2 (the 2.4 diff-forward pass) --
see the work order in `../../../../LIBKERNL-PLAN.md`. Move them back
to `..` (and re-add to `KERNLFUNCS` in the Makefile) when that pass
needs them; until then they are reference material only.
