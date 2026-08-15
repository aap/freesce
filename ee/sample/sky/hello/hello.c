/*
 * freesce SKY hello -- the minimal EE program for the SKY simulator.
 *
 * Runs the complete free startup chain: crt0 clears the machine,
 * zeroes .bss, asks libkernl for a stack, runs _InitSys/FlushCache,
 * the .init chain, registers .fini with atexit(), calls main(), and
 * exit() runs the atexit handlers (.fini included) before halting
 * the simulator.
 *
 * Printing goes through the simulator's monitor (break 0xffff2); see
 * monitor.c / monitor.s and the README.
 */

extern int printf(const char *fmt, ...);
extern int atexit(void (*fn)(void));

static int
fib(int n)
{
	return n < 2 ? n : fib(n - 1) + fib(n - 2);
}

static void
bye(void)
{
	printf("exit chain: atexit() ran\n");
}

int
main(int argc, char **argv)
{
	printf("hello from freesce on the SKY simulator\n");
	printf("fib(10) = %d\n", fib(10));
	atexit(bye);
	return 0;
}
