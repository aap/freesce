#ifndef _DEVVIF1_H_
#define _DEVVIF1_H_

#include <eetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	uint32_t row[4];
	uint32_t col[4];
	uint32_t mask;
	uint32_t code;
	uint32_t stat;
	uint16_t itop, itops;
	uint16_t base, offset;
	uint16_t top, tops;
	uint16_t mark;
	uint16_t num;
	uint8_t  error;
	uint8_t  cl, wl;
	uint8_t  cmod;
	uint8_t  pad;
} sceDevVif1Cnd;

void sceDevVif1Reset(void);

int sceDevVif1Pause(int mode);

int sceDevVif1Continue(void);

uint32_t sceDevVif1PutErr(int interrupt, int miss1, int miss2);

uint32_t sceDevVif1GetErr(void);

int sceDevVif1GetCnd(sceDevVif1Cnd *);

int sceDevVif1PutFifo(uint128_t *addr, int n);

int sceDevVif1GetFifo(uint128_t *addr, int n);

#ifdef __cplusplus
}
#endif

#endif /* _DEVVIF1_H_ */
