/* tty.c -- the DECI2 TTY, protocol 0x210.
 *
 * This is where a printf() on a real PS2 ends up: newlib's write() calls
 * sceTtyWrite() (see ttyglue.c), which packs the text into a DECI2 packet
 * and asks the kernel's DECI2 manager to send it to the host debugger.
 * The manager is asynchronous -- it calls back into sceTtyHandler() as the
 * link becomes ready -- so a write hands over one packet and then spins on
 * sceDeci2Poll() until the handler says the packet is gone.
 *
 * Reading is the mirror image: the manager delivers incoming packets to the
 * handler, which copies the text into a 256-byte ring, and sceTtyRead()
 * drains the ring a line at a time.  The ring is what decouples the
 * interrupt-driven arrival from the polling reader; nothing else here needs
 * to be interrupt-safe, because a write blocks the caller anyway.
 *
 * Both packet buffers are addressed through the uncached segment
 * (| 0x20000000): the manager fills and drains them from interrupt context
 * behind the EE's back, so the D-cache must not be allowed to hold a stale
 * copy.  That is also why sceTtyInit() flushes the cache first.
 *
 * Reconstructed from SCE's tty.o (2.0/DTL-S12010; carryover member,
 * 4/7 functions changed from 1.0 -- see LIBKERNL-PLAN.md's Milestone
 * 1.5 tty.o RESULTS).  2.4 diff-forward (landed): 6 of 7 functions are
 * byte-identical to 2.0 (confirmed via extracted-object diff against
 * /usr/local/sce_24/ee/lib/libkernl.a) -- only sceTtyWrite changed,
 * same DIntr/EIntr-call swap as cache.o/intr.o's landings, but
 * unconditional both ways here (no `flag = _fs_eie()` gate at either
 * vintage, matching 2.0's own unconditional di-loop/ei already).  Two
 * behaviours worth pointing out because they are not obvious and are
 * deliberate:
 *
 *   - sceTtyWrite() turns '\n' into "\r\n" but counts the '\r' against the
 *     256-byte packet limit, so a buffer full of newlines transfers only
 *     128 characters per call and returns 128, not 256.  Callers loop.
 *   - a READ event with param == 0 means "the packet is complete", not
 *     "zero bytes arrived": that is when the payload is moved into the
 *     ring.  DECI2_READ and DECI2_READDONE share the same arm, which is
 *     why the object dispatches on param rather than on the event.
 */
#include "libkernl.h"
#include "eekernel.h"
#include <deci2.h>

#define TTY_PROTO	0x210		/* DECI2 protocol number of the TTY */

#define UNCACHED(p)	((int)(p) | 0x20000000)

/* Packet size the manager and the host agree on.  Both buffers are whole
 * packets, header included, because sceDeci2ExRecv() delivers raw packets. */
#define PKTSIZE		320
#define PKTHDRSIZE	12
#define DATASIZE	(PKTSIZE - PKTHDRSIZE)

/* Longest run of text one packet carries.  Smaller than DATASIZE; SCE's
 * limit, and it is what bounds the pack loop in sceTtyWrite. */
#define MAXTEXT		256

/* Ring the handler fills and sceTtyRead drains. */
#define QSIZE		256

typedef struct {
	sceDeci2Hdr	hdr;
	unsigned int	port;		/* TTY channel; only ever 0 here    */
	char		data[DATASIZE];
} TtyPacket;

typedef struct {
	int		size;
	volatile int	count;		/* written by the handler           */
	unsigned char	*rptr;
	unsigned char	*wptr;
	unsigned char	buf[QSIZE];
} Queue;

typedef struct {
	volatile int	socket;
	int		wlen;		/* bytes of the packet still to send */
	unsigned int	racc;		/* bytes of the packet received so far */
	volatile int	busy;		/* a write is in flight              */
	unsigned char	*wptr;		/* next byte to hand the manager     */
	TtyPacket	*rbuf;		/* uncached alias of rbuf below      */
	Queue		*q;
	int		reserved[5];	/* SCE's struct is 48 bytes; the rest
					 * is not touched by this object     */
} TtyInfo;

#ifdef FREESCE_SKY_STUBS

/* There is no DECI2 manager and no host link behind the simulator, so the
 * TTY talks to the SKY monitor instead: `break 0xffff2' calls the host's
 * printf with the format string in $a0 and one integer argument in $a1.
 * One character at a time is the only shape that fits that ABI for
 * arbitrary text -- the buffer handed to write() is not NUL-terminated, so
 * "%s" is not an option.
 *
 * Spelled as the two 10-bit halves the instruction really has, so that both
 * ee-gcc 2.9's assembler and binutils 15 accept it; see Exit.c. */
static void
sky_putc(int c)
{
	register int fmt __asm__("$4") = (int)"%c";
	register int arg __asm__("$5") = c;

	__asm__ volatile("break 0x3ff,0x3f2"
			 : : "r"(fmt), "r"(arg) : "memory");
}

int
sceTtyInit(void)
{
	return 1;
}

int
sceTtyWrite(const void *buf, unsigned int len)
{
	const char *p = buf;
	unsigned int i;

	for(i = 0; i < len; i++)
		sky_putc((unsigned char)p[i]);
	return (int)len;
}

int
sceTtyRead(void *buf, unsigned int len)
{
	(void)buf; (void)len;
	return 0;			/* the monitor has no input side */
}

#else

int  kprintf(const char *fmt, ...);

static TtyInfo	tinfo;
static unsigned char wbuf[PKTSIZE];
static unsigned char rbuf[PKTSIZE];

/* ------------------------------------------------------------------ *
 * the ring
 * ------------------------------------------------------------------ */

static Queue *
QueueInit(int size)
{
	static Queue q;

	q.size = size;
	q.count = 0;
	q.wptr = q.buf;
	q.rptr = q.buf;
	return &q;
}

/* Called after the byte at wptr/rptr has been written/read -- the caller
 * does the access itself, these only advance the pointer and the count. */
static void
QueuePeekWriteDone(Queue *q)
{
	q->count++;
	if(++q->wptr == q->buf + q->size)
		q->wptr = q->buf;
}

static void
QueuePeekReadDone(Queue *q)
{
	q->count--;
	if(++q->rptr == q->buf + q->size)
		q->rptr = q->buf;
}

/* ------------------------------------------------------------------ *
 * the DECI2 protocol handler
 * ------------------------------------------------------------------ */

static void
sceTtyHandler(int event, int param, void *opt)
{
	TtyInfo *ti = opt;
	unsigned char *p;
	int i, len;

	switch(event){
	case DECI2_READ:
	case DECI2_READDONE:
		if(param != 0){
			/* another chunk of an incoming packet */
			if(ti->racc + param > PKTSIZE)
				kprintf("TTY: packet size larger than expect\n");
			param = sceDeci2ExRecv(ti->socket,
					       (unsigned char *)ti->rbuf + ti->racc,
					       param);
			if(param < 0)
				kprintf("TTY: receive error");
			ti->racc += param;
		}else{
			/* the packet is complete: move its text into the ring */
			p = (unsigned char *)ti->rbuf;
			len = ti->rbuf->hdr.len;
			for(i = PKTHDRSIZE; i < len; i++){
				*ti->q->wptr = p[i];
				QueuePeekWriteDone(ti->q);
			}
			ti->racc = 0;
		}
		break;

	case DECI2_WRITE:
		/* the link can take some of what sceTtyWrite queued */
		len = sceDeci2ExSend(ti->socket, ti->wptr, ti->wlen);
		if(len < 0){
			kprintf("TTY: send err %d\n", len);
			ti->busy = 0;
		}else{
			ti->wptr += len;
			ti->wlen -= len;
		}
		break;

	case DECI2_WRITEDONE:
		if(ti->wlen != 0)
			kprintf("TTY: err ti->wlen=%08x\n", ti->wlen);
		ti->busy = 0;
		break;
	}
}

/* ------------------------------------------------------------------ *
 * the public entries
 * ------------------------------------------------------------------ */

int
sceTtyInit(void)
{
	TtyInfo *ti = &tinfo;
	TtyPacket *w;

	FlushCache(0);
	ti->socket = sceDeci2Open(TTY_PROTO, ti, sceTtyHandler);
	if(ti->socket < 0)
		return 0;

	ti->busy = 0;
	ti->wlen = 0;
	ti->racc = 0;
	ti->rbuf = (TtyPacket *)UNCACHED(rbuf);
	w = (TtyPacket *)UNCACHED(wbuf);
	ti->wptr = (unsigned char *)w;

	/* the outgoing header never changes after this; only hdr.len does,
	 * and sceTtyWrite sets it per packet */
	w->hdr.proto = TTY_PROTO;
	w->hdr.src = 'E';		/* Emotion Engine */
	w->hdr.dest = 'H';		/* Host           */
	w->hdr.rsvd = 0;
	w->port = 0;

	ti->q = QueueInit(QSIZE);
	return 1;
}

int
sceTtyWrite(const void *buf, unsigned int len)
{
	TtyInfo *ti = &tinfo;
	const char *src = buf;
	TtyPacket *w;
	char *p;
	int n, nout, cnt;

	if(ti->busy)
		return -1;		/* the previous packet is still going */
	/* 2.0 verifies the disable actually took hold before proceeding
	 * (di does not take effect until the pipeline drains -- see
	 * DIntr.c) instead of 1.0's unconditional single `di` (no diei.o
	 * yet at 1.0). 2.4 calls DIntr() directly instead of inlining the
	 * loop, same swap as cache.c's SyncDCache/InvalidDCache. */
	DIntr();

	w = (TtyPacket *)UNCACHED(wbuf);
	ti->busy = 1;
	p = w->data;
	ti->wptr = (unsigned char *)w;
	n = 0;				/* bytes packed  */
	nout = 0;			/* bytes consumed from the caller */
	cnt = (int)len;
	while(cnt-- != 0){
		if(*src == '\n'){
			*p++ = '\r';
			if(++n >= MAXTEXT)
				break;
		}
		*p++ = *src++;
		nout++;
		if(++n >= MAXTEXT)
			break;
	}

	ti->wlen = n + PKTHDRSIZE;
	w->hdr.len = ti->wlen;
	if(sceDeci2ReqSend(ti->socket, w->hdr.dest) < 0){
		ti->busy = 0;
		EIntr();
		return -1;
	}

	/* the handler clears busy once the manager has taken the whole
	 * packet; poll it out rather than sleeping, because a write can
	 * come from anywhere including before the scheduler exists */
	while(ti->busy)
		sceDeci2Poll(ti->socket);

	EIntr();
	return nout;
}

int
sceTtyRead(void *buf, unsigned int len)
{
	TtyInfo *ti = &tinfo;
	char *p = buf;
	Queue *q;
	int n;

	for(n = 0; n < (int)len; n++){
		q = ti->q;
		while(q->count == 0)		/* the handler fills it */
			;
		p[n] = *ti->q->rptr;
		QueuePeekReadDone(ti->q);
		if(p[n] == '\n' || p[n] == '\r')
			return n + 1;		/* a line ends the read */
	}
	return n;
}

#endif
