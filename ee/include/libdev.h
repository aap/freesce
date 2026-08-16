#ifndef _LIBDEV_H_
#define _LIBDEV_H_

/* libdev - the dev-mode control library: VU0/VU1/GIF/VIF0/VIF1 access
 * from the EE plus the development console/font (devfont). */

#include <devvu0.h>
#include <devvu1.h>
#include <devgif.h>
#include <devvif0.h>
#include <devvif1.h>
#include <devfont.h>

#ifdef __cplusplus
extern "C" {
#endif

void *sceDevGetErxEntries(void);

#ifdef __cplusplus
}
#endif

#endif /* _LIBDEV_H_ */
