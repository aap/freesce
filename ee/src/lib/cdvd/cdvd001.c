/*
 * cdvd001.c -- sceCdIntToPos, as cdvd001.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

sceCdlLOCCD *
sceCdIntToPos(int i, sceCdlLOCCD *p)
{
	int sec, min;

	sec = (i + 150) / 75;
	min = sec / 60;
	p->minute = itob(min);
	p->second = itob(sec % 60);
	p->sector = itob((i + 150) % 75);
	return p;
}
