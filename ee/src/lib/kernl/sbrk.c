/* sbrk: newlib's malloc grows the heap through this and nothing else.
 *
 * The break starts at _end -- the first address past the program -- and may
 * not pass EndOfHeap(), which is what InitHeap() told the kernel.  Bracketed
 * by DIntr/EIntr because malloc can be called from an interrupt handler and
 * the read-modify-write of the break is not otherwise atomic.  SCE's glue.o
 * does exactly this.
 */
#include "libkernl.h"
#include "eekernel.h"
#include <errno.h>

extern int _end;

static char *brk;

void *
sbrk(int incr)
{
	char *old, *new;
	int en;

	en = DIntr();
	if(brk == 0)
		brk = (char *)&_end;
	old = brk;
	new = old + incr;
	if((char *)EndOfHeap() < new){
		errno = ENOMEM;
		if(en)
			EIntr();
		return (void *)-1;
	}
	brk = new;
	if(en)
		EIntr();
	return old;
}
