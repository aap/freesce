SKY simulator issues — hardware-behavior tracker
================================================

Findings where the SKY simulator (ee-run) deviates from EE hardware.
Scope: the 2.9-sky-990430 branch — the tree freesce builds ee-run and
ee-gdb from (worktree at /u/aap/src/ps2rev/eegcc/2.9-sky-990430/src).
The 990721 in-tree SKY has a byte-identical DMA/GIF core (cmp-verified
2026-08-16: sky-dma.c, sky-device.c, sky-engine.c, sky-gpuif.c), so
these findings apply to both vintages.

Policy (aap, 2026-08-16):
- The shipped sim stays PRISTINE — no runtime patches for TOOL-kernel
  emulation, ever (see ps2-reversing skill, refs/sky-libgpu2-final-
  state.md "Workflow rule").
- Functional deviations from hardware behavior are tracked here and
  may be fixed later on a dedicated branch in the aap/ee-gcc repo
  (e.g. 2.9-sky-990430-fsc).  Accuracy (cycle/timing fidelity vs
  hardware) is a SEPARATE concern and deliberately out of scope for
  the first fixes pass.
- Categories: [BUG] = hardware would not do this / would not fault;
  [GAP] = hardware has it, sim doesn't; [ACC] = accuracy/timing
  deviation, benign; [AUDIT] = needs verification against hardware
  docs before classifying.

S#1  [BUG] IMT burst path breaks under chain-mode DMA
    Setting GIF_MODE.IMT (bit 2; mdmaInit writes GIF_MODE = 4) flips
    the sim's queue engine onto the IMT burst path: queue advances in
    GIF_IMAGE_IMT_BURST chunks with GIF_PATH_END_OF_IMT_BURST flags
    (sky-gpuif.c ~611-628), and the queue-advance arithmetic faults in
    gif_advance_current_path_queue (sky-gpuif.c ~954).  Hardware:
    IMT is a legal mode (intermittent transfer — precisely what
    RenderWare/librw use for interleaved texture transfers, together
    with PATH3 masking); it must not fault or corrupt the queue.
    Workaround: clear GIF_MODE after init in the test program
    (earth.c writes 0 to 0xB0003010 after mdmaInit) — keep the sim
    pristine.  Latent trap: anything that legitimately sets IMT
    (RW-style transfers) will hit this.
    Seen: libgpu2 earth via mdma chain DMA, 2026-08-16.

S#2  [BUG] Queue realloc corrupts PACKED packets > 4096 rows
    GIF_QUEUE_INCREMENT = 4096: when the queue reallocs, processed
    rows go one-off — first entry lost, one row read past the packet
    end.  Hardware: queue depth is fixed and deep; no such corruption.
    Workaround: keep PACKED packets under 4096 iterations, use IMAGE
    mode for bulk data.
    Seen: libgpu2 earth texture bursts, 2026-08-16.

S#3  [GAP] DMAC models only channels 0-2
    The sim implements DMAC channels for VIF0, VIF1 and GIF only;
    resetting/touching channels 3-9 (fromSPR, toSPR, SIF0/SIF1,
    IPU-from/to, SIF2) causes a SIGBUS instead of being modeled.
    Hardware: all ten channels exist.
    Seen: skytest DMA experiments, 2026-08-16.

S#4  [ACC] Extra PRIM(0) writes in the GIF stream
    The sim emits an extra PRIM(0) write at stream start and after
    each IMAGE packet.  Harmless here (TME=0 prims never rasterize in
    the model) but it is a stream artifact hardware would not
    produce.  Do not chase it in test outputs.
    Seen: libgpu2 earth stream traces, 2026-08-16.

S#5  [AUDIT] A+D NREG != 1 silently mangles the stream
    An A+D tag with NREG=3 makes the sim cycle A+D,PRIM,PRIM and
    silently corrupt the stream instead of erroring.  Hardware
    behaviour for invalid A+D descriptors needs checking against the
    GIF docs before classifying (silent corruption either way is
    unfriendly).  The sim's behaviour for the valid case (NREG=1,
    word1 = 0x10004000) is correct.
    Seen: libgpu2 earth package builder, 2026-08-16.

S#6  [AUDIT] IMT + M3R (PATH3 masking) interplay — the RW pattern
    GIF_MODE.M3R implements the pending-flag dance (sky-gpuif.c
    ~265-285: if PATH3 is active the mask waits for completion,
    GIF_FLAG_M3R_PENDING).  RenderWare/librw texture transfers set
    IMT and use PATH3 masking as a matter of course — the combination
    of S#1 and the M3R pending path has never been exercised
    together.  Before any RW build can run under ee-run, both need an
    audit against the hardware GIF docs (M3R semantics on interrupt
    of PATH3, the IMT burst size GIF_IMAGE_IMT_BURST vs the hardware
    constant).
    Seen: analysis only, 2026-08-16.

S#7  [ACC] GIF_MODE is write-only in the sim
    GIF_MODE reads do not return the written value; only M3R/IMT are
    mirrored into GIF_STAT.  Hardware: GIF_MODE is a write register
    on hardware as well — the mirrored bits in GIF_STAT are the
    readable state.  Recorded because "read back 0" probes mislead;
    check GIF_STAT instead.
    Seen: libgpu2 earth GIF_MODE probe, 2026-08-16.

Historical (fixed before either snapshot we hold):
- sky-vu.c FBRST control-bit interpretation — fixed 1999-02-05
  (ChangeLog.sky), present in both 990430 and 990721.
- sky-interact.c print_pipe %f-without-.f printf fixes — fixed
  1999-07-12, only in the 990721 tree (the missed diff).

Also NOT sim issues (user-side discipline, from the same session):
- FIFO writes must be 16-byte qwords (hardware-correct; use
  u_long128 load/store — the 2.9-era ee-gcc does no 128-bit math).
- mdma's GIF_MODE=4 IMT poke is correct program behaviour; the fault
  is S#1, not the program.
