/*
 * cdvd023.c -- sceCdSetEEReadMode, as cdvd023.o in the original libcdvd.a.
 */

#include "libcdvd_i.h"

uint32_t
sceCdSetEEReadMode(uint32_t mode)
{
	uint32_t old;

	WaitSema(_sceCd_ncmd_semid);
	old = _sceCd_ee_read_mode;
	_sceCd_ee_read_mode = mode;
	SignalSema(_sceCd_ncmd_semid);
	return old;
}
