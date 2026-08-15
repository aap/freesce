/* read/write/sceResetttyinit: newlib's stdio, routed to the TTY.
 *
 * These three are one object rather than three because they share the
 * "have we opened the TTY yet" flag, exactly as SCE's glue.o does -- the
 * first read or write on a standard descriptor calls sceTtyInit() and the
 * rest go straight through.  Splitting them would mean exporting that flag
 * as a fourth symbol nobody else has any business seeing.
 *
 * Descriptors are the standard three and nothing else: read takes fd 0,
 * write takes fd 1 and 2, and anything else fails.  There is no file system
 * behind them -- see open.c.
 *
 * Neither call sets errno on failure, which is SCE's behaviour, not an
 * oversight here.
 */
#include "libkernl.h"

int sceTtyInit(void);
int sceTtyRead(void *buf, unsigned int len);
int sceTtyWrite(const void *buf, unsigned int len);

static int ttyinited;

/* Called after an IOP reboot has taken the TTY down with it, so the next
 * read or write opens it again. */
void
sceResetttyinit(void)
{
	ttyinited = 0;
}

int
write(int fd, const void *buf, unsigned int len)
{
	if((unsigned)(fd - 1) >= 2)	/* stdout and stderr only */
		return -1;
	if(!ttyinited){
		if(sceTtyInit() == 0)
			return -1;
		ttyinited = 1;
	}
	return sceTtyWrite(buf, len);
}

int
read(int fd, void *buf, unsigned int len)
{
	if(fd != 0)			/* stdin only */
		return -1;
	if(!ttyinited){
		if(sceTtyInit() == 0)
			return -1;
		ttyinited = 1;
	}
	return sceTtyRead(buf, len);
}
