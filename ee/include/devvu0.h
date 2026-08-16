#ifndef _DEVVU0_H_
#define _DEVVU0_H_

#include <eetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	uint128_t vf[32];
	uint32_t status;
	uint32_t mac;
	uint32_t clipping;
	uint32_t r, i, q;
	uint16_t vi[16];
} sceDevVu0Cnd;

void sceDevVu0Reset(void);

int sceDevVu0Pause(void);

int sceDevVu0Continue(void);

void sceDevVu0PutDBit(int bit);

void sceDevVu0PutTBit(int bit);

int sceDevVu0GetDBit(void);

int sceDevVu0GetTBit(void);

void sceDevVu0Exec(uint16_t addr);

uint16_t sceDevVu0GetTpc(void);

int sceDevVu0GetCnd(sceDevVu0Cnd *cnd);

int sceDevVu0PutCnd(sceDevVu0Cnd *cnd);

#ifdef __cplusplus
}
#endif

#endif /* _DEVVU0_H_ */
