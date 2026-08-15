/*
 * Out-of-line copies of the DMAtag helpers, matching defence.o in the
 * original libdma.a.
 *
 * libdma.h declares them "extern __inline__", so gcc emits no standalone
 * copy.  Defining INLINE to nothing before including the header turns them
 * into real functions, which is what a translation unit that failed to inline
 * them (or that took their address) will link against.
 *
 * Named libdma_defence.c rather than defence.c because libpc.a has a
 * defence.o of its own -- see libpc_defence.c.
 */

#define INLINE
#include <libdma.h>
