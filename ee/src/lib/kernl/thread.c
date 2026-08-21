/* thread.c -- 2.0 libkernl member thread.o.  Brand new at 2.0: none of
 * its three names exist in 1.0's klib.o at all.  InitThread() lazily
 * creates one dedicated, priority-1 helper thread (topThread) whose
 * only job is running WakeupThread()/RotateThreadReadyQueue() in real
 * thread context on behalf of the two interrupt-context wrappers this
 * file also provides: raw hardware can't run those two calls directly
 * from interrupt level, so iWakeupThread/iRotateThreadReadyQueue queue
 * a one-shot command into a shared topArg struct and iSignalSema()
 * topThread's semaphore instead.  iWakeupThread additionally special-
 * cases the case where the *current* execution context (probed via an
 * undocumented raw syscall -47, called directly inline -- no klib.o
 * name claims that slot) is not the thread it's being asked to wake,
 * falling back to the plain raw interrupt syscall (_iWakeupThread,
 * -52) instead of the topThread defer path.  iRotateThreadReadyQueue
 * has no such fast path -- it always defers.
 *
 * Reversed from DTL-S12010 libkernl.a(thread.o); built with
 * 2.9-ee-990721 (make kernl-check).
 */
#include "libkernl.h"

/* Not in any shared header -- kprintf.c declares its own prototype
 * locally too (see kprintf.c), so do the same here rather than adding
 * it to libkernl.h for one caller. */
int kprintf(const char *fmt, ...);

#ifdef FREESCE_SKY_STUBS

/* No kernel on the simulator: no real threads, no real interrupt
 * delivery to defer from (see EnableInt.c) -- these three stay the
 * same no-op stubs klib.c used to carry under these names. */

int InitThread(void)                    { return 0; }
int iWakeupThread(int tid)              { (void)tid; return 0; }
int iRotateThreadReadyQueue(int prio)   { (void)prio; return 0; }

#else

struct _fs_topargS {
	int cmd;
	int id;
};

static int topId = 0;
static char stack[1024];
static struct _fs_topargS topArg;
static int topSema;

static void
topThread(void *arg)
{
	struct _fs_topargS *ta = arg;

	for (;;) {
		WaitSema(topSema);
		switch (ta->cmd) {
		case 0:
			WakeupThread(ta->id);
			break;
		case 1:
			RotateThreadReadyQueue(ta->id);
			break;
		default:
			kprintf("## internel error in libkernl.a!\n");
			break;
		}
	}
}

int
InitThread(void)
{
	struct SemaParam sp;
	struct ThreadParam tp;
	int tid;

	if (topId > 0)
		return topId;

	sp.currentCount = 0;
	sp.maxCount = 255;
	topSema = CreateSema(&sp);
	if (topSema >= 0) {
		tp.entry = topThread;
		tp.stack = stack;
		tp.stackSize = 1024;
		tp.gpReg = _gp;
		tp.initPriority = 0;
		topId = tid = CreateThread(&tp);
		if (tid >= 0) {
			StartThread(tid, &topArg);
			ChangeThreadPriority(GetThreadId(), 1);
			return topId;
		}
		DeleteSema(topSema);
	}
	return -1;
}

int
iWakeupThread(int tid)
{
	int cur = _fs_sc1(-47, tid);

	if (cur != tid)
		return _iWakeupThread(tid);

	if ((unsigned int)cur >= 256 || topId == 0)
		return -1;

	topArg.cmd = 0;
	topArg.id = cur;
	iSignalSema(topSema);
	return cur;
}

int
iRotateThreadReadyQueue(int prio)
{
	if ((unsigned int)prio >= 128 || topId == 0)
		return -1;

	topArg.id = prio;
	topArg.cmd = 1;
	iSignalSema(topSema);
	return prio;
}

#endif /* FREESCE_SKY_STUBS */
