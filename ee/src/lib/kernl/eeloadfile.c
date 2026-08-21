/* eeloadfile.c -- 2.0 EE-side IOP module/ELF loader (libkernl member
 * eeloadfile.o).  Replaces 1.0's eeloadelf.c (sceSifLoadElf only);
 * this is the *small* 2.0 shape (7 functions) -- 2.4 grows a
 * LoadStartModule/StopModule/UnloadModule/SearchModuleBy* family this
 * member does not have.
 *
 * All seven entry points share one 512-byte request/reply buffer
 * (_senddata) and one bind helper (_lf_bind), which binds the IOP
 * `loadfile.irx` server (0x80000006, distinct from 1.0 eeloadelf's
 * 0x80000004 "loadelf" server) and, on a *fresh* bind only, also
 * fetches the server's version via a one-off fno=0xff RPC (no
 * request payload, 4-byte reply) and caches it in _lfversion.
 * _lf_version() then memcmp()s that cached reply against
 * __ps2_klibinfo__+12 (the 4 trailing version-digit bytes of the
 * library's own "PsIIlibkernlNNNN" tag) on every call, matching the
 * 2.0 readme's documented "sceOpen() version check against
 * loadfile.irx" behaviour.
 *
 * Request buffer layout (512B = 4+4+252+252, one sceSifCallRpc per
 * call, always fno-dispatched to the *same* IOP function 4/6/0xff/
 * 2/3 -- offset 0 is a shared slot whose meaning depends on which
 * entry point is filling it):
 *   sceSifLoadModuleBuffer (fno 6): [0]=addr [4]=arglen [8..259]=
 *     unused (kept zeroed by BSS, never written) [260..511]=args
 *   _sceSifLoadModule (path variant, fno = its own 4th arg, 0 from
 *     the public sceSifLoadModule): [0]=arglen [8..259]=path
 *     [260..511]=args
 *   _sceSifLoadElfPart (fno 1 from both public callers): [8..259]=
 *     name [260..511]=secname; reply reuses the same buffer, 16B:
 *     [0]=epc [4]=gp (sp/dummy are NOT written -- reproduced as-is)
 *   sceSifGetIopAddr/SetIopAddr (fno 3/2): [0]=id [4]=type [8]=value
 *     (Get/Set's own value width, byte/half/word per type)
 *
 * __ps2_klibinfo__ is a real 2.0 klib.o export (content
 * "PsIIlibkernl2000", confirmed against the DTL-S12010 reference)
 * that freesce's own klib.c does not define, since that member stays
 * 1.0-vintage for this milestone (LIBKERNL-PLAN.md's minimal
 * eeloadfile.o-only step). Defined here as a minimal stand-in --
 * move to klib.c if/when a full 2.0 klib rebuild happens. This
 * supersedes LIBKERNL-PLAN.md's earlier "no new external
 * dependencies" note, which was written before this disassembly.
 *
 * Reversed from DTL-S12010 libkernl.a(eeloadfile.o); built with
 * 2.9-ee-990721 (make kernl-check).
 */
#include "devtab.h"
#include "sifdev.h"

struct SifClient {		/* 1.0 sceSifClientData: 40 bytes, server @36 */
	u_int sdat[2];
	u_int rdat[2];
	void *buff;
	void *cbuf;
	u_int pad0;
	u_int pad1;
	u_int pad2;
	void *server;
};

extern int sceSifBindRpc(struct SifClient *, int, int);
extern int sceSifCallRpc(struct SifClient *, int, int, void *, int,
                         void *, int, void *, void *);
extern void *memcpy(void *, const void *, u_int);
extern void *memset(void *, int, u_int);
extern int   memcmp(const void *, const void *, u_int);
extern char *strncpy(char *, const char *, u_int);

extern char __ps2_klibinfo__[];

static int _bind_check = -1;
static u_char _senddata[512] __attribute__((aligned(64)));
static struct SifClient cd;
static u_char _lfversion[4];

static int _lf_bind(void)
{
	int r;

	if (_bind_check < 0) {
	l_bind:
		r = sceSifBindRpc(&cd, 0x80000006, 0);
		if (r < 0)
			return -1;
		if (cd.server == 0) {
			int j;

			j = 0x100000;
			do {
				j--;
			} while (j != -1);
			goto l_bind;
		}
		_bind_check = 0;
		r = sceSifCallRpc(&cd, 0xff, 0, 0, 0, _senddata, 4, 0, 0);
		if (r < 0)
			return -SCE_ECALLMISS;
		memcpy(_lfversion, _senddata, 4);
	}
	return 0;
}

static int _lf_version(void)
{
	return memcmp(_lfversion, __ps2_klibinfo__ + 12, 4);
}

int sceSifLoadFileReset(void)
{
	_bind_check = -1;
	memset(_lfversion, 0, 4);
	return 0;
}

int sceSifLoadModuleBuffer(const void *addr, int args, const char *argp)
{
	int r;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if (_lf_version() != 0)
		return -SCE_EVERSIONMISS;
	*(u_int *)_senddata = (u_int)addr;
	if (argp == 0) {
		*(u_int *)(_senddata + 4) = 0;
	} else if (args >= 253) {
		memcpy(_senddata + 260, argp, 252);
		*(u_int *)(_senddata + 4) = 252;
	} else {
		memcpy(_senddata + 260, argp, args);
		*(u_int *)(_senddata + 4) = args;
	}
	r = sceSifCallRpc(&cd, 6, 0, _senddata, 512, _senddata, 4, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	return *(u_int *)_senddata;
}

static int _sceSifLoadModule(const char *path, int args, const char *argp,
                             int fno)
{
	int r;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if (_lf_version() != 0)
		return -SCE_EVERSIONMISS;
	strncpy((char *)_senddata + 8, path, 252);
	_senddata[259] = 0;
	if (argp == 0) {
		_senddata[260] = 0;
		*(u_int *)_senddata = 0;
	} else if (args >= 253) {
		memcpy(_senddata + 260, argp, 252);
		*(u_int *)_senddata = 252;
	} else {
		memcpy(_senddata + 260, argp, args);
		*(u_int *)_senddata = args;
	}
	r = sceSifCallRpc(&cd, fno, 0, _senddata, 512, _senddata, 4, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	return *(u_int *)_senddata;
}

int sceSifLoadModule(const char *filename, int args, const char *argp)
{
	return _sceSifLoadModule(filename, args, argp, 0);
}

static int _sceSifLoadElfPart(const char *name, const char *secname,
                              sceExecData *data, int fno)
{
	int r;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if (_lf_version() != 0)
		return -SCE_EVERSIONMISS;
	strncpy((char *)_senddata + 8, name, 252);
	_senddata[259] = 0;
	strncpy((char *)_senddata + 260, secname, 252);
	_senddata[511] = 0;
	r = sceSifCallRpc(&cd, fno, 0, _senddata, 512, _senddata, 16, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	if ((data->epc = *(u_int *)_senddata) == 0)
		return -SCE_ELOADMISS;
	data->gp = *(u_int *)(_senddata + 4);
	return 0;
}

int sceSifLoadElfPart(const char *name, const char *secname,
                      sceExecData *data)
{
	return _sceSifLoadElfPart(name, secname, data, 1);
}

int sceSifLoadElf(const char *name, sceExecData *data)
{
	return _sceSifLoadElfPart(name, "all", data, 1);
}

int sceSifGetIopAddr(uint32_t id, void *result, int type)
{
	int r;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if ((u_int)type >= 3)
		return -SCE_ETYPEMISS;
	*(u_int *)_senddata = id;
	*(u_int *)(_senddata + 4) = type;
	r = sceSifCallRpc(&cd, 3, 0, _senddata, 32, _senddata, 32, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	if (type == SCE_SIF_TYPECHAR) {
		*(u_char *)result = *(u_char *)_senddata;
	} else if (type == SCE_SIF_TYPESHORT) {
		*(unsigned short *)result = *(unsigned short *)_senddata;
	} else if (type == SCE_SIF_TYPEINT) {
		*(u_int *)result = *(u_int *)_senddata;
	} else {
		return -SCE_ETYPEMISS;
	}
	return 0;
}

int sceSifSetIopAddr(uint32_t id, void *value, int type)
{
	int r;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	*(u_int *)_senddata = id;
	*(u_int *)(_senddata + 4) = type;
	if (type == SCE_SIF_TYPECHAR) {
		*(u_char *)(_senddata + 8) = *(u_char *)value;
	} else if (type == SCE_SIF_TYPESHORT) {
		*(unsigned short *)(_senddata + 8) = *(unsigned short *)value;
	} else if (type == SCE_SIF_TYPEINT) {
		*(u_int *)(_senddata + 8) = *(u_int *)value;
	} else {
		return -SCE_ETYPEMISS;
	}
	r = sceSifCallRpc(&cd, 2, 0, _senddata, 32, _senddata, 16, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	return 0;
}
