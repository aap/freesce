/*
 * libgraph - erxexport.o
 *
 * Hands out the address of the ERX export table built by libgraph_entry.s, so
 * a relocatable module can find the library's entry points at runtime.
 */

extern void *_sceGraph_entry[];

void *
sceGsGetErxEntries(void)
{
	return _sceGraph_entry;
}
