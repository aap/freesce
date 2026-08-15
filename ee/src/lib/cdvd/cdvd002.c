/*
 * cdvd002.c -- sceCdPosToInt, as cdvd002.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

int
sceCdPosToInt(sceCdlLOCCD *p)
{
	return (btoi(p->minute) * 60 + btoi(p->second)) * 75 +
	    btoi(p->sector) - 150;
}
