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
 *
 * 2.4 diff-forward (landed): topArg's single pending command slot
 * (2.0: {cmd,id}, silently overwritten if a second i-context defer
 * lands before topThread gets scheduled to drain the first) becomes a
 * 512-entry ring buffer -- {int rdidx; int wridx; struct {u8 cmd, id;}
 * q[512];}, confirmed via extracted-object diff against the real 2.4
 * thread.o (.bss grows from 1036B to 2064B, all of it topArg: 8B
 * header + 512*2B queue = 1032B). topThread now masks-and-advances
 * rdidx (`& 0x1ff`) to find its slot each wakeup instead of reading
 * topArg directly; iWakeupThread/iRotateThreadReadyQueue do the same
 * with wridx to claim a slot before writing cmd/id and signalling --
 * safe without locking since all three producers only ever run from
 * interrupt context, which is already serialized on real hardware.
 * `iSuspendThread` is a brand new third producer/command (cmd 2,
 * same shape as iWakeupThread including the current-context probe and
 * _iSuspendThread interrupt-syscall fallback) -- klib.o's own raw
 * `iSuspendThread` slot (-56) renames to `_iSuspendThread` to make
 * room for this file's public wrapper, moved to its own tiny member
 * _iSuspendThread.c (same split as _iWakeupThread.c), see klib.c's own
 * header comment. InitThread also gains an explicit `topArg.rdidx =
 * topArg.wridx = 0` before StartThread -- defensive (nothing can reach
 * the ring before topId goes positive at the very end of a successful
 * init) but present in the real object, so reproduced as found.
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
int iSuspendThread(int tid)             { (void)tid; return 0; }

#else

struct _fs_topqueS {
	unsigned char cmd;
	unsigned char id;
};

struct _fs_topargS {
	int rdidx;
	int wridx;
	struct _fs_topqueS q[512];
};

static int topId = 0;
static char stack[1024];
static int topSema;
static struct _fs_topargS topArg;

static void
topThread(void *arg)
{
	struct _fs_topargS *ta = arg;
	unsigned int idx;

	for (;;) {
		WaitSema(topSema);
		idx = ta->rdidx & 0x1ff;
		ta->rdidx = idx + 1;
		switch (ta->q[idx].cmd) {
		case 0:
			WakeupThread(ta->q[idx].id);
			break;
		case 1:
			RotateThreadReadyQueue(ta->q[idx].id);
			break;
		case 2:
			SuspendThread(ta->q[idx].id);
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
			topArg.rdidx = 0;
			topArg.wridx = 0;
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
	unsigned int idx;

	if (cur != tid)
		return _iWakeupThread(tid);

	if ((unsigned int)cur >= 256 || topId == 0)
		return -1;

	idx = topArg.wridx & 0x1ff;
	topArg.wridx = idx + 1;
	topArg.q[idx].cmd = 0;
	topArg.q[idx].id = cur;
	iSignalSema(topSema);
	return cur;
}

int
iRotateThreadReadyQueue(int prio)
{
	unsigned int idx;

	if ((unsigned int)prio >= 128 || topId == 0)
		return -1;

	idx = topArg.wridx & 0x1ff;
	topArg.wridx = idx + 1;
	topArg.q[idx].cmd = 1;
	topArg.q[idx].id = prio;
	iSignalSema(topSema);
	return prio;
}

int
iSuspendThread(int tid)
{
	int cur = _fs_sc1(-47, tid);
	unsigned int idx;

	if (cur != tid)
		return _iSuspendThread(tid);

	if ((unsigned int)cur >= 256 || topId == 0)
		return -1;

	idx = topArg.wridx & 0x1ff;
	topArg.wridx = idx + 1;
	topArg.q[idx].cmd = 2;
	topArg.q[idx].id = cur;
	iSignalSema(topSema);
	return cur;
}

#endif /* FREESCE_SKY_STUBS */
