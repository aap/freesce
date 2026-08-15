/*
 * Matches erxexport.o in the original libvu0.a.
 */

extern void *_sceVu0_entry[];

void *
sceVu0GetErxEntries(void)
{
	return _sceVu0_entry;
}
