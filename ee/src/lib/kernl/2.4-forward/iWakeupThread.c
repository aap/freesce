/* iWakeupThread: wake a thread, interrupt-context aware (reversed from
 * 3.0.3 libkernl.a thread.o @0x1c8; identical in 2.4).
 *
 * The raw syscall (_iWakeupThread, see _iWakeupThread.c) cannot wake
 * the CALLING thread from interrupt context, so that case queues the
 * tid in topArg's 512-entry ring and signals topSema; the main-thread
 * scheduler drains the ring and performs the real wakeup (in the
 * original thread.o that consumer lives in InitThread/StartThread,
 * which freesce does not implement yet).
 *
 * Returns the tid on success (any queued wakeup counts as success),
 * -1 for an invalid tid or an uninitialised main thread.
 */
#include "libkernl.h"

#define WAKE_RING_SIZE	512

static struct {
	int head;			/* unused here (ring consumer's field) */
	int idx;			/* write index, masked by the consumer */
	uint8_t ring[WAKE_RING_SIZE][2];	/* flag byte + tid */
} topArg;

static int topSema;			/* bss, thread.o: topSema */
static volatile int topId;		/* .data, thread.o: topId.  volatile so
					 * gcc 15's IPA does not fold topId != 0
					 * (it is a TU-private static that nothing
					 * in THIS file writes -- in the original
					 * thread.o InitThread/StartThread write
					 * it; freesce does not implement those
					 * yet, the ring consumer lives there) */

#ifdef FREESCE_SKY_STUBS

int
iWakeupThread(int tid)
{
	(void)tid;
	return 0;
}

#else

int
iWakeupThread(int tid)
{
	int thid;
	int i;

	thid = _fs_sc0(-47);		/* iGetThreadId, inlined as the object does */
	if (thid != tid)
		return _iWakeupThread(tid);
	if (thid < 256 && topId != 0) {
		i = topArg.idx & (WAKE_RING_SIZE - 1);
		topArg.idx = i + 1;
		topArg.ring[i][0] = 0;
		topArg.ring[i][1] = thid;
		iSignalSema(topSema);
		return thid;
	}
	return -1;
}

#endif
