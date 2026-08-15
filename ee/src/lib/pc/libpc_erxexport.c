/*
 * Matches erxexport.o in the original libpc.a.
 */

extern void *_scePc_entry[];

void *
scePcGetErxEntries(void)
{
	return _scePc_entry;
}
