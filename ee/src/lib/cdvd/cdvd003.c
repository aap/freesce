/*
 * cdvd003.c -- sceCdGetReadPos, as cdvd003.o in the original libcdvd.a.
 *
 * The read position word is DMA'd by the IOP into _sceCd_Read_cur_pos, so
 * it is read through the 0x20000000 uncached-accelerated alias; the value
 * is only valid once a read has completed (func number 1 recorded).
 */

#include "libcdvd_i.h"

uint32_t
sceCdGetReadPos(void)
{
	if (sceCdCbfunc_num != 1)
		return 0;
	return *(volatile uint32_t *)CD_UNCACHED(&_sceCd_Read_cur_pos);
}
