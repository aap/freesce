/* sceSifSetReg: write one of the four SIF hardware registers (syscall 121). */
#include "libkernl.h"

#ifdef FREESCE_SKY_STUBS

unsigned int
sceSifSetReg(unsigned int reg, unsigned int val)
{
	(void)reg;
	(void)val;
	return 0;
}

#else

unsigned int
sceSifSetReg(unsigned int reg, unsigned int val)
{
	return (unsigned int)_fs_sc2(121, (int)reg, (int)val);
}

#endif
