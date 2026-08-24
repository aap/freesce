#ifndef _LIBDMA_H_
#define _LIBDMA_H_

#include <eeregs.h>
#include <eetypes.h>


#ifndef SCE_DMA_VIF0
#define SCE_DMA_VIF0        0
#define SCE_DMA_VIF1        1
#define SCE_DMA_GIF         2
#define SCE_DMA_fromIPU     3
#define SCE_DMA_toIPU       4
#define SCE_DMA_SIF0        5
#define SCE_DMA_SIF1        6
#define SCE_DMA_SIF2        7
#define SCE_DMA_fromSPR     8
#define SCE_DMA_toSPR       9
#endif

typedef struct _sceDmaTag sceDmaTag __attribute__ ((aligned(16)));
struct _sceDmaTag {
	uint16_t           qwc;    /* transfer count */
	uint8_t            mark;   /* mark */
	uint8_t            id;     /* tag */
	struct _sceDmaTag *next;  /* next tag */
	uint32_t           p[2];   /* padding */
};


typedef struct {
	uint8_t  sts;            /* stall source */
	uint8_t  std;            /* stall drain */
	uint8_t  mfd;            /* MFIFO drain */
	uint8_t  rcycle;         /* release cycle */
	uint16_t express;        /* express channel mask */
	uint16_t notify;         /* notify channel mask */
	uint16_t sqwc;           /* Interleave skip qword count */
	uint16_t tqwc;           /* Interleave transfer qword count */
	void    *rbadr;          /* MFIFO Ring buffer address */
	uint32_t rbmsk;          /* MFIFO Ring buffer mask */
} sceDmaEnv;

typedef struct {
	         tD_CHCR   chcr;   uint32_t  p0[3];  /* channel control */
	volatile void      *madr;  uint32_t  p1[3];  /* memory address */
	volatile uint32_t   qwc;   uint32_t  p2[3];  /* transfer count */
	volatile sceDmaTag *tadr;  uint32_t  p3[3];  /* tag address */
	volatile void      *as0;   uint32_t  p4[3];  /* address stack */
	volatile void      *as1;   uint32_t  p5[3];  /* address stack */
	         uint32_t   p6[4];                  /* pad */
	         uint32_t   p7[4];                  /* pad */
	volatile void      *sadr;  uint32_t  p8[3];  /* spr address */
} sceDmaChan;

#ifdef __cplusplus
extern "C" {
#endif

int sceDmaReset(int mode);
int sceDmaPutEnv(sceDmaEnv *env);
sceDmaEnv *sceDmaGetEnv(sceDmaEnv *env);
void *sceDmaPutStallAddr(void *addr);
sceDmaChan *sceDmaGetChan(int id);
void sceDmaSend(sceDmaChan *d, void *tag);
void sceDmaSendN(sceDmaChan *d, void *addr, int size);
void sceDmaSendI(sceDmaChan *d, void *addr, int size);
void sceDmaRecv(sceDmaChan *d);
void sceDmaRecvN(sceDmaChan *d, void *addr, int size);
void sceDmaRecvI(sceDmaChan *d, void *addr, int size);
int sceDmaSync(sceDmaChan *d, int mode, int timeout);
int sceDmaWatch(sceDmaChan *d, void *addr, int mode, int timeout);
uint32_t sceDmaPause(sceDmaChan *d);
int sceDmaRestart(sceDmaChan *d, uint32_t chcr);
/* sceDmaGetErxEntries and the ERX module table don't exist yet at 2.4 -- see
 * libdma.a's own member list (libdma.o + libdma_defence.o, no entry/
 * erxexport members). */

#ifdef __cplusplus
}
#endif

/*
 * DMAtag construction.
 *
 * These are inline in the original library too; libdma.a carries out-of-line
 * copies in defence.o for translation units that end up not inlining them,
 * which is what libdma_defence.c rebuilds.  Everything below was recovered
 * from that object.
 *
 * A tag is one qword.  id holds the DMAtag id in bits 6..4, with bit 7 the
 * IRQ flag -- that is the only difference between each Add* and its AddI*
 * twin.  Adding a tag advances *tag past the tag and any inline data.
 */

/*
 * "extern __inline__" has to keep its gnu89 meaning -- inline here, no
 * out-of-line copy emitted, libdma_defence.o supplies the one copy for
 * callers that do not inline.  Under C99 rules the same spelling emits an
 * external definition in every translation unit instead, so on a compiler
 * new enough to have it, ask for the old semantics explicitly.
 */
#ifndef INLINE
#if defined(__GNUC__) && __GNUC__ >= 4
#define INLINE  extern __inline__ __attribute__((gnu_inline))
#else
#define INLINE  extern __inline__
#endif
#endif

#define setADR(v,x)	{if ((v)!=(void *)-1) (v)=(sceDmaTag *)(x);}
#define setQWC(v,x)	(v)=(x)
#define setCHCR(v,m,d)	(v).MOD=(m),(v).DIR=(d),(v).STR=1
#define settag(t,i,a,q)	(t)->id=(i),(t)->next=(sceDmaTag *)(a),(t)->qwc=(uint16_t)(q)

INLINE sceDmaTag *sceDmaGetNextTag(sceDmaTag *tag);
INLINE sceDmaTag *sceDmaGetNextTag(sceDmaTag *tag)
{
	switch (tag->id&0x70) {
		case 0x30:
		case 0x40:
		return(tag+1);
		case 0x10:
		return(tag+1+tag->qwc);
		case 0x20:
		case 0x50:
		return(tag->next);
	}
	return(0);
}

/* mark tag..next as an express (PCE on) region */
INLINE void sceDmaAddExpress(sceDmaTag *tag);
INLINE void sceDmaAddExpress(sceDmaTag *tag)
{
	sceDmaTag *ntag;
	if ((ntag = sceDmaGetNextTag(tag)) != 0) {
		tag ->id = (uint8_t)((tag->id&0xf0)|0x0c);	/* PCE: on  */
		ntag->id = (uint8_t)((tag->id&0xf0)|0x08);	/* PCE: off */
	}
}

INLINE void *sceDmaAddRef(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddRef(sceDmaTag **tag, int qwc, void *addr)
{
	settag(*tag,0x30,addr,qwc);
	(*tag)++;
	return(addr);
}

INLINE void *sceDmaAddRefe(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddRefe(sceDmaTag **tag, int qwc, void *addr)
{
	settag(*tag,0x00,addr,qwc);
	(*tag)++;
	return(addr);
}

INLINE void *sceDmaAddRefs(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddRefs(sceDmaTag **tag, int qwc, void *addr)
{
	settag(*tag,0x40,addr,qwc);
	(*tag)++;
	return(addr);
}

INLINE void *sceDmaAddCont(sceDmaTag **tag, int qwc);
INLINE void *sceDmaAddCont(sceDmaTag **tag, int qwc)
{
	void *ret;
	settag(*tag,0x10,0,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddNext(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddNext(sceDmaTag **tag, int qwc, void *addr)
{
	void *ret;
	settag(*tag,0x20,addr,qwc);
	ret  = *tag+1;
	*tag = (sceDmaTag *)addr;
	return(ret);
}

INLINE void *sceDmaAddCall(sceDmaTag **tag, int qwc, void *ctag);
INLINE void *sceDmaAddCall(sceDmaTag **tag, int qwc, void *ctag)
{
	void *ret;
	settag(*tag,0x50,ctag,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddRet(sceDmaTag **tag, int qwc);
INLINE void *sceDmaAddRet(sceDmaTag **tag, int qwc)
{
	void *ret;
	settag(*tag,0x60,0,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddEnd(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddEnd(sceDmaTag **tag, int qwc, void *addr)
{
	void *ret;
	settag(*tag,0x70,addr,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddDest(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddDest(sceDmaTag **tag, int qwc, void *addr)
{
	void *ret;
	settag(*tag,0x10,addr,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddDests(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddDests(sceDmaTag **tag, int qwc, void *addr)
{
	void *ret;
	settag(*tag,0x00,addr,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddIRef(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddIRef(sceDmaTag **tag, int qwc, void *addr)
{
	settag(*tag,0x30|0x80,addr,qwc);
	(*tag)++;
	return(addr);
}

INLINE void *sceDmaAddIRefe(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddIRefe(sceDmaTag **tag, int qwc, void *addr)
{
	settag(*tag,0x00|0x80,addr,qwc);
	(*tag)++;
	return(addr);
}

INLINE void *sceDmaAddIRefs(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddIRefs(sceDmaTag **tag, int qwc, void *addr)
{
	settag(*tag,0x40|0x80,addr,qwc);
	(*tag)++;
	return(addr);
}

INLINE void *sceDmaAddICont(sceDmaTag **tag, int qwc);
INLINE void *sceDmaAddICont(sceDmaTag **tag, int qwc)
{
	void *ret;
	settag(*tag,0x10|0x80,0,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddINext(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddINext(sceDmaTag **tag, int qwc, void *addr)
{
	void *ret;
	settag(*tag,0x20|0x80,addr,qwc);
	ret  = *tag+1;
	*tag = (sceDmaTag *)addr;
	return(ret);
}

INLINE void *sceDmaAddICall(sceDmaTag **tag, int qwc, void *ctag);
INLINE void *sceDmaAddICall(sceDmaTag **tag, int qwc, void *ctag)
{
	void *ret;
	settag(*tag,0x50|0x80,ctag,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddIRet(sceDmaTag **tag, int qwc);
INLINE void *sceDmaAddIRet(sceDmaTag **tag, int qwc)
{
	void *ret;
	settag(*tag,0x60|0x80,0,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddIEnd(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddIEnd(sceDmaTag **tag, int qwc, void *addr)
{
	void *ret;
	settag(*tag,0x70|0x80,addr,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddIDest(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddIDest(sceDmaTag **tag, int qwc, void *addr)
{
	void *ret;
	settag(*tag,0x10|0x80,addr,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

INLINE void *sceDmaAddIDests(sceDmaTag **tag, int qwc, void *addr);
INLINE void *sceDmaAddIDests(sceDmaTag **tag, int qwc, void *addr)
{
	void *ret;
	settag(*tag,0x00|0x80,addr,qwc);
	ret = *tag+1;
	(*tag) += qwc+1;
	return(ret);
}

#undef setADR
#undef setQWC
#undef setCHCR
#undef settag
#undef INLINE

#endif
