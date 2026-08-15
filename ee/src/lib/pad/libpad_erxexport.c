/*
 * Matches erxexport.o in the original libpad.a.
 */

extern void *_scePad_entry[];

void *
scePadGetErxEntries(void)
{
	return _scePad_entry;
}
