/*
 * Matches erxexport.o in the original libcdvd.a.
 */

extern void *_sceCd_entry[];

void *
sceCdGetErxEntries(void)
{
	return _sceCd_entry;
}
