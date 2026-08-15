# libkernl API extension — extracted contract notes

For whoever implements the missing libkernl functions (demoreel's gap
list, as of 2026-08-15): EIntr, DIntr, AddIntcHandler,
RemoveIntcHandler, EnableIntc, DisableIntc, AddDmacHandler,
EnableDmac, SyncDCache, VSync, VSync2, SetGsCrt, GsPutIMR.

All facts below were extracted from the SDK's shipped libkernl.a
(/usr/local/sce/ee/lib/libkernl.a, members in /tmp/klib/), reference
only — implement cleanly.

## Which are syscalls and which are hardware code

Raw syscalls (li $v1, N; syscall; jr $ra):
  AddIntcHandler       syscall 16   (klib.o; AddIntcHandler2 = same)
  AddDmacHandler       syscall 18   (klib.o; AddDmacHandler2 = same)
  SetGsCrt             syscall 2    (klib.o)
  GsPutIMR             syscall 113  (klib.o; iGsPutIMR = -113, i.e. the
                                    i-variants use NEGATIVE numbers)
  RemoveIntcHandler    syscall 17   (by convention; verify in klib.o)
  RemoveDmacHandler    syscall 19   (by convention; verify in klib.o)
Also present: FullReset 0, ResetEE 1, _Exit 4, _LoadExecPS2 6,
_ExecPS2 7.  ps2sdk's kernel.h lists the standard numbers as a
cross-check.

NOT syscalls (pure hardware code — transcribe the algorithm, don't
invent):
  EIntr/DIntr (diei.o):
    DIntr: mfc0 v1,$12 (Status); if !(v1 & 0x10000 /*EIE*/) return 0;
           else { di; sync.p; loop: mfc0 v0,$12; if (v0 & 0x10000)
           goto loop; } return 1.   (spin until EIE clears)
    EIntr: mfc0 v0,$12; and v0,0x10000; ei; return (v0 != 0).
    I.e. return the PREVIOUS EIE state as a boolean.
  SyncDCache(addr, size) (cache.o _sceSDC):
    two passes over the range in 16-byte... (index) steps:
      pass 1: sync; cache 0x10,0(idx); sync   (store D, index)
              + bounds checks via mfc0 $28 (TagLo? — actually it reads
              the cache size config) — full loop in cache.o disasm
      pass 2: sync; cache 0x14,1(idx); sync   (wb-invalidate D, index)
    plus range-end guard loops.  Copy the exact opcode mix: 0x10 store
    then 0x14 writeback-invalidate, with sync before/after each.
  VSync(mode)/VSync2(mode,field,stop) (glue.o):
    VSync: v0 = DIntr(); write INTC_STAT (0x1000f000) = 4; sync;
           spin: lw v0, 0x1000f000; check the GS bit (0x4? verify);
           loop until set; clear it; EIntr() if DIntr returned 1.
    VSync2 is the same shape plus field/stop handling — full disasm in
    glue.o.
  EnableIntc/DisableIntc/EnableDmac/DisableDmac (intr.o):
    C wrappers: call QueryIntrContext() (itself a table syscall, see
    below) to decide between the i-variant syscalls (iEnableIntc etc.:
    negative table numbers, in intr.o) and the plain path; the common
    non-interrupt-context path is what demoreel exercises.
  QueryIntrContext (intr.o): returns non-zero when running in an
  interrupt context.  SCE's whole kernel API goes through the
  system-call table that _InitSys installs (initsys.o
  InitSystemCallTableAddress); the i-syscalls are negative table
  indices, the public syscalls positive kernel numbers.

## freesce conventions for the implementation

- one function per object in libkernl/ (SCE archive granularity, so
  links mixing freesce + SCE libkernl never pull duplicates).
- TWO flavours like the existing members: default = hardware/SCE
  contract; -DFREESCE_SKY_STUBS = simulator stubs (no kernel on SKY).
- SKY: EIntr/DIntr can be REAL (cop0 works in the sim); the syscall
  wrappers and VSync/SyncDCache should be stubs (no kernel, and
  whether the sim drives INTC interrupts is unverified — a real VSync
  would spin forever if it doesn't).
- Real-PS2 flavour for the syscalls: plain `li $v1,N; syscall` in the
  existing libkernl style (see InitHeap.c etc. — hand-written .s or
  inline asm in C; the 2.9 gas does NOT fill delay slots: .set
  noreorder + explicit nops).
- SCE's eekernel.h declares most of these (the other agent verified
  eekernel.h is complete against the SDK), so match those signatures.

## Status of the demoreel link (newlib landed)

With newlib (libc.a/libm.a installed in the toolchain prefix) the
demoreel link is 0-undefined using: freesce crt+libs + SCE libkernl.a
+ SCE libscf.a/libsdr.a + -lc -lm.  After this libkernl work lands,
only libscf/libsdr (SIF RPC — other agent) remain borrowed.
