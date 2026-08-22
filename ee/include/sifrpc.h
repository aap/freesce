/*
 * sifrpc.h -- EE-side RPC over the SIF.
 *
 * freesce replacement for the SDK header of the same name.  No deliberate
 * differences: nothing here names `long`, and the structs are laid out
 * field-for-field as the SDK has them, since the IOP side reads them.
 */

#ifndef _SIFRPC_H_DEFS
#define _SIFRPC_H_DEFS

#include <stdint.h>

#if defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus)
extern "C" {
#endif

typedef struct _sif_rpc_data {
    void     *paddr;                /* packet address */
    uint32_t  pid;                  /* packet id      */
    int       sema_id;              /* wait semaphore (2.0; 1.0 held a thread id here instead) */
    uint32_t  mode;                 /* call mode      */
} sceSifRpcData;

typedef void (*sceSifEndFunc)(void *);

typedef struct _sif_client_data {
    struct _sif_rpc_data  rpcd;
    uint32_t              command;
    void                 *buff;
    void                 *gp;
    sceSifEndFunc         func;
    void                 *para;
    struct _sif_serve_data *serve;
} sceSifClientData;

typedef struct _sif_receive_data {
    struct _sif_rpc_data  rpcd;
    void                 *src;
    void                 *dest;
    int                   size;
} sceSifReceiveData;

typedef void *(*sceSifRpcFunc)(uint32_t, void *, int);

typedef struct _sif_serve_data {
    uint32_t          command;
    sceSifRpcFunc     func;
    void             *buff;
    int               size;
    sceSifRpcFunc     cfunc;
    void             *cbuff;
    int               csize;
    sceSifClientData *client;
    void             *paddr;
    uint32_t          fno;
    void             *receive;
    int               rsize;
    int               rmode;
    uint32_t          rid;
    struct _sif_serve_data *link;
    struct _sif_serve_data *next;
    struct _sif_queue_data *base;
} sceSifServeData;

typedef struct _sif_queue_data {
    int               key;
    int               active;
    struct _sif_serve_data *link;
    struct _sif_serve_data *start;
    struct _sif_serve_data *end;
    struct _sif_queue_data *next;
} sceSifQueueData;

/* call & bind mode */
#define SIF_RPCM_NOWAIT     0x01    /* do not wait for end of function      */
#define SIF_RPCM_NOWBDC     0x02    /* no write back d-cache, EE only       */

/* error numbers */
#define SIF_RPCE_GETP       1       /* fail to get packet data              */
#define SIF_RPCE_SENDP      2       /* fail to send dma packet              */
#define SIF_RPCE_CSEMA      3       /* fail to get sema                     */

void sceSifInitRpc(uint32_t mode);
void sceSifExitRpc(void);

int  sceSifBindRpc(sceSifClientData *, uint32_t, uint32_t);
int  sceSifCallRpc(sceSifClientData *, uint32_t, uint32_t, void *, int,
                   void *, int, sceSifEndFunc, void *);

int  sceSifCheckStatRpc(sceSifRpcData *);

void sceSifSetRpcQueue(sceSifQueueData *, int);
sceSifServeData *sceSifGetNextRequest(sceSifQueueData *);
void sceSifExecRequest(sceSifServeData *);
void sceSifRegisterRpc(sceSifServeData *, uint32_t, sceSifRpcFunc, void *,
                       sceSifRpcFunc, void *, sceSifQueueData *);
void sceSifRpcLoop(sceSifQueueData *);
int  sceSifGetOtherData(sceSifReceiveData *, void *, void *, int size,
                        uint32_t mode);
sceSifServeData  *sceSifRemoveRpc(sceSifServeData *, sceSifQueueData *);
sceSifQueueData  *sceSifRemoveRpcQueue(sceSifQueueData *);

#if defined(_LANGUAGE_C_PLUS_PLUS)||defined(__cplusplus)||defined(c_plusplus)
}
#endif

#endif /* _SIFRPC_H_DEFS */
