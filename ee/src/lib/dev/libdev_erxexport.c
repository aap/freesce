/*
 * Matches erxexport.o in the original libdev.a.
 */

extern void *_sceDev_entry[];

void *
sceDevGetErxEntries(void)
{
	return _sceDev_entry;
}
