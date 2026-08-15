/*
 * Matches erxexport.o in the original libdma.a.
 *
 * Hands out the address of the ERX export table built by libdma_entry.s, so
 * a relocatable module can find the library's entry points at runtime.
 */

extern void *_sceDma_entry[];

void *
sceDmaGetErxEntries(void)
{
	return _sceDma_entry;
}
