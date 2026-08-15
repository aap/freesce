/* freesce IOP crt0 -- module startup for the IOP.

 * Clean-room reimplementation.  The IOP kernel loads a module's LOAD
 * segment, resolves its import stubs, and enters start() with
 * (argc, argv).  start() runs main() and returns the module's exit
 * code.  A module that wants to stay resident must do so from main()
 * (typically by starting a thread and blocking).
 */

extern void Exit(int code);            /* kernelloader export */

int main(int argc, char *argv[]);

/* WEAK: modules that define their own start() (the common case)
 * override this one; the crt0's stays for modules that don't.
 * gcc 2.8.1 ignores __attribute__((weak)) on mips, so do it at the
 * assembler level. */
__asm__(".weak start");
int start(int argc, char *argv[])
{
    return main(argc, argv);
}

void _exit(int code)
{
    Exit(code);
    for (;;)
        ;
}

void exit(int code)
{
    _exit(code);
}

/* gcc 2.8.1 calls __main at the top of main() to run initialisers. */
void __main(void)
{
}
