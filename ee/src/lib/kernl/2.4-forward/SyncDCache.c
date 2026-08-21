/* SyncDCache: write back and invalidate the data cache over [start, end).
 *
 * DELIBERATE SIMPLIFICATION, and the only one in libkernl.  SCE's cache.o
 * walks the range 64 bytes at a time and, for each of the two ways, loads
 * the tag (`cache 0x10'/DXLTG), masks it with 0xfffff000, checks it against
 * the range and writes the line back only if it hits (`cache 0x14'/DXWBIN).
 * freesce flushes the whole data cache instead, which is a superset of the
 * requested range: correct, and slower in proportion to how little of the
 * cache the caller actually cared about.  The exact two-way walk is worth
 * having if this ever shows up in a profile; it is not worth guessing at.
 */
#include "libkernl.h"
#include "eekernel.h"

void
SyncDCache(void *start, void *end)
{
	(void)start;
	(void)end;
#ifndef FREESCE_SKY_STUBS
	FlushCache(0);
#endif
}
