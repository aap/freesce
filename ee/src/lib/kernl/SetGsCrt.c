/* SetGsCrt: program the GS CRTC -- interlace, video mode, field/frame
 * (syscall 2).  Declared in libgraph/libgraph_i.h rather than a public
 * header, because the SDK does not declare it either. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

int
SetGsCrt(short inter, short omode, short ffmode)
{
	(void)inter; (void)omode; (void)ffmode;
	return 0;		/* the simulator drives no CRT */
}

#else

int
SetGsCrt(short inter, short omode, short ffmode)
{
	return _fs_sc3(2, inter, omode, ffmode);
}

#endif
