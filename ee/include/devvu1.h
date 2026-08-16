#ifndef _DEVVU1_H_
#define _DEVVU1_H_

#include <eetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	uint128_t vf[32];
	uint32_t status;
	uint32_t mac;
	uint32_t clipping;
	uint32_t r, i, q, p;
	uint16_t vi[16];
} sceDevVu1Cnd;

void sceDevVu1Reset(void);

int sceDevVu1Pause(void);

int sceDevVu1Continue(void);

void sceDevVu1PutDBit(int bit);

void sceDevVu1PutTBit(int bit);

int sceDevVu1GetDBit(void);

int sceDevVu1GetTBit(void);

void sceDevVu1Exec(uint16_t addr);

uint16_t sceDevVu1GetTpc(void);

int sceDevVu1GetCnd(sceDevVu1Cnd *cnd);

int sceDevVu1PutCnd(sceDevVu1Cnd *cnd);

#ifdef __cplusplus
}
#endif

#endif /* _DEVVU1_H_ */
