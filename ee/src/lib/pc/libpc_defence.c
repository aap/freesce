/*
 * Out-of-line copies of the scePcGetCounter* readers, matching defence.o in
 * the original libpc.a.
 *
 * libpc.h declares them "extern __inline__", so gcc emits no standalone copy.
 * Defining INLINE to nothing before including the header turns them into real
 * functions, which is what a translation unit that failed to inline them (or
 * that took their address) will link against.
 *
 * Named libpc_defence.c rather than defence.c because libdma.a has a
 * defence.o of its own, for libdma.h's inline DMAtag helpers.
 */

#define INLINE
#include <libpc.h>
