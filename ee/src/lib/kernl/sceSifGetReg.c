/* sceSifGetReg: read one of the four SIF hardware registers (syscall 122).
 * SIF_MSCOM / SIF_SMCOM / SIF_MSFLG / SIF_SMFLG, see <sif.h>. */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

unsigned int
sceSifGetReg(unsigned int reg)
{
	(void)reg;
	return 0;
}

#else

unsigned int
sceSifGetReg(unsigned int reg)
{
	return (unsigned int)_fs_sc1(122, (int)reg);
}

#endif
