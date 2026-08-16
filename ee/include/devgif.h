#ifndef _DEVGIF_H_
#define _DEVGIF_H_

#include <eetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	uint128_t tag;
	uint32_t stat;
	uint32_t count;
	uint32_t p3count;
	uint32_t p3tag;
	uint32_t pad;
} sceDevGifCnd;

void sceDevGifReset(void);

int sceDevGifPause(void);

int sceDevGifContinue(void);

void sceDevGifPutImtMode(int);

uint32_t sceDevGifGetImtMode(void);

int sceDevGifPutP3msk(int enable);

int sceDevGifGetP3msk(void);

int sceDevGifGetCnd(sceDevGifCnd *);

int sceDevGifPutFifo(uint128_t *addr, int n);

#ifdef __cplusplus
}
#endif

#endif /* _DEVGIF_H_ */
