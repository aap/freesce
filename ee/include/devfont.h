#ifndef _DEVFONT_H_
#define _DEVFONT_H_

#include <eetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Dev-mode console/font API lives in devfont.o's 18 sceDevCons*
 * functions (Attribute, ClearBox, Clear, Close, Draw, DrawS, Frame,
 * Get, Init, Locate, Message, Move, Open, Printf, Put, Ref, Rollup,
 * SetColor) -- see the erx table in libdev_entry.s.  freesce does not
 * implement devfont.o yet; do NOT declare prototype guesses here
 * (earlier sceDevFont* names were invented and wrong). */

#ifdef __cplusplus
}
#endif

#endif /* _DEVFONT_H_ */
