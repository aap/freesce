#ifndef _DEVVIF0_H_
#define _DEVVIF0_H_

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
	uint16_t mark;
	uint16_t num;
	uint8_t  error;
	uint8_t  cl, wl;
	uint8_t  cmod;
	uint8_t  pad;
} sceDevVif0Cnd;

void sceDevVif0Reset(void);

int sceDevVif0Pause(int mode);

int sceDevVif0Continue(void);

uint32_t sceDevVif0PutErr(int interrupt, int miss1, int miss2);

uint32_t sceDevVif0GetErr(void);

int sceDevVif0GetCnd(sceDevVif0Cnd *);

int sceDevVif0PutFifo(uint128_t *addr, int n);

#ifdef __cplusplus
}
#endif

#endif /* _DEVVIF0_H_ */
