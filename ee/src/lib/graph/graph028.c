/*
 * libgraph - graph028.o
 *
 * Reverse engineered from scelibs/graph028.o.
 */

#include "libgraph_i.h"

int
sceGsSwapDBuffDc(sceGsDBuffDc *db, int id)
{
	id &= 1;
	sceGsPutDispEnv(&db->disp[id]);
	if (id)
		return sceGsPutDrawEnv(&db->giftag1);
	return sceGsPutDrawEnv(&db->giftag0);
}
