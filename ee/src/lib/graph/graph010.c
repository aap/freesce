/*
 * libgraph - graph010.o
 *
 * Reverse engineered from scelibs/graph010.o.
 */

#include "libgraph_i.h"

/*
 * Point the GS at the other half of a double buffer.  disp[] is indexed by
 * id, but the draw environments are separate members, hence the branch.
 */
int
sceGsSwapDBuff(sceGsDBuff *db, int id)
{
	id &= 1;
	sceGsPutDispEnv(&db->disp[id]);
	if (id)
		return sceGsPutDrawEnv(&db->giftag1);
	return sceGsPutDrawEnv(&db->giftag0);
}
