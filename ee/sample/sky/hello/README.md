# SKY hello

Minimal EE program built entirely with the free SDK
(/usr/local/freesce) and run on the SKY simulator -- the early 1998
Emotion Engine emulator (R5900 CPU, VU0/VU1, VIF/GIF/DMA, GS register
map), sources at ~/src/ps2rev/eegcc/2.9-sky-990430/src.

## Build and run

    make          # build hello.elf
    make run      # run it on the simulator
    ee-run hello.elf # same thing by hand (ee-run lives in
                      # /usr/local/freesce/ee/gcc/bin)

Expected output:

    hello from freesce on the SKY simulator
    fib(10) = 55
    exit chain: atexit() ran

exit code 0. The "exit chain" line proves the full startup contract
works end to end: crt0 -> main -> exit -> atexit handlers -> .fini.

## How it fits together

  crt0_sky.o    the simulator flavour of freesce crt0.s: clears GPRs/
                FPRs, zeroes .bss, then instead of raw kernel syscalls
                calls libkernl stubs (the sim has no kernel) and skips
                `ei` (the sim raises a spurious interrupt the moment IE
                is set).  The hardware flavour crt0.o is byte-identical
                to the standard SDK's crt0.
  libkernl_sky.a  simulator stubs for the boot contract:
                InitMainThread returns the fixed sim stack
                (0x00ff8000, below the 16MB of backed RAM), Exit and
                ExitThread are break 0xffff0, everything else is a
                no-op.  libkernl.a is the real-syscall flavour.
  monitor.c/s   a tiny printf/atexit/exit on the simulator's break
                ABI; see the file header for the break codes.
  app.cmd       the EE link script (same structure as the standard
                SDK's app.cmd: .text at 0x00100000, _gp at
                ALIGN(128)+0x7ff0, .spad at 0x70000000).

## Simulator ABI (breaks)

    break 0xffff2   printf(fmt, arg): fmt in $a0, ONE int arg in $a1
    break 0xffff0   halt, exit code 0
    break 0xfffff   halt, exit code 15
    break 0xffff1   load next program (multiphase mode)

## Simulator limits (read before writing bigger programs)

- 16MB of RAM backed (TLB maps 32MB but 16-32MB is unbacked). Keep
  the stack and all data below 0x01000000.
- No kernel: syscalls don't exist; use the libkernl_sky stubs.
- Don't use raw `ei` (spurious interrupt into the fake monitor ROM);
  go through _freesce_EnableInt.
- argc is 0 and argv empty on the sim -- the kernel fills _args on
  real hardware.
- --help lists the simulator's logging options (-l gif|gs|vif0|...
  unit tracing, --enable-gs, --screen-refresh, interactive VU
  debugging).

More substantial sim programs live in the sim's own test tree:
/u/aap/src/ps2rev/eegcc/2.9-sky-990430/src/tests/ (VCALLMS/VU0 round trips, MEM
macros, toolchain chain, and t5_crt/ the full crt bring-up).
