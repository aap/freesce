/* eeloadfile.c -- 2.0 EE-side IOP module/ELF loader (libkernl member
 * eeloadfile.o).  Replaces 1.0's eeloadelf.c (sceSifLoadElf only);
 * 2.0's own shape had 7 functions -- 2.4 grows a LoadStartModule/
 * StopModule/UnloadModule/SearchModuleBy* family (landed, see the
 * "2.4 diff-forward" note near the end of this comment).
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
 * __ps2_klibinfo__ is a real klib.o export now defined in klib.c
 * itself (content "PsIIlibkernl2540" at 2.4 -- see klib.c's own header
 * comment for that finding); this file just references it via
 * `extern`.
 *
 * Reversed from DTL-S12010 libkernl.a(eeloadfile.o); built with
 * 2.9-ee-990721 (make kernl-check).
 *
 * 2.4 diff-forward (landed): `_lf_version` gains a second, wildcard
 * acceptable version ("....", see its own comment). The
 * addr/args/argp request-building logic that used to live directly in
 * `sceSifLoadModuleBuffer` moves into a new static
 * `_sceSifLoadModuleBuffer`, gaining a `result` out-parameter (the
 * response's second word, previously discarded) -- both
 * `sceSifLoadModuleBuffer` and the new `sceSifLoadStartModuleBuffer`
 * are now thin callers. `_sceSifLoadModule` gains the same `result`
 * out-param, and its existing `fno` parameter moves to 5th position
 * (register $t0, this file's established >4-arg convention) to make
 * room -- `sceSifLoadModule`/new `sceSifLoadStartModule` are its thin
 * callers, both still passing fno 0. Four brand-new public entries:
 * `sceSifStopModule` (fno 7, SCE duplicates _sceSifLoadModuleBuffer's
 * whole body rather than sharing it, reproduced as observed),
 * `sceSifUnloadModule`/`sceSifSearchModuleByAddress` (fnos 8/10,
 * single-word requests), `sceSifSearchModuleByName` (fno 9, same
 * name-in-buffer shape as _sceSifLoadModule's path handling). All
 * seven new/changed functions' signatures came from sifdev.h's
 * existing declarations (already present, unused until now).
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
/* New at 2.4: a second acceptable version tag _lf_version also treats
 * as a match, alongside __ps2_klibinfo__'s own. A real pointer
 * variable (confirmed via the object's .data relocation, a 4B R_MIPS_32
 * pointer into .rodata -- not an inline array), not guessed at. */
static const char *_lf_wild = "....";

static int _lf_bind(void)
{
	int r;
	int j;

	if (_bind_check >= 0)
		goto out;
l_bind:
	r = sceSifBindRpc(&cd, 0x80000006, 0);
	if (r < 0)
		return -1;
	if (cd.server == 0)
		goto l_wait;
	_bind_check = 0;
	r = sceSifCallRpc(&cd, 0xff, 0, 0, 0, _senddata, 4, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	memcpy(_lfversion, _senddata, 4);
	return 0;
l_wait:
	j = 0x100000;
	do {
		j--;
	} while (j != -1);
	goto l_bind;
out:
	return 0;
}

/* 2.4 diff-forward (landed): gains a second, wildcard acceptable
 * version -- if the IOP server's reported version matches neither
 * __ps2_klibinfo__'s own tag NOR "....", NOW returns a clean boolean
 * (0/1) instead of memcmp's raw tri-state result; matched either way,
 * returns 0. Confirmed via extracted-object diff against the real 2.4
 * eeloadfile.o (48B -> 144B) -- the shape of a genuinely new fallback
 * check, not a register-allocation residual. */
static int _lf_version(void)
{
	int r = 0;

	if (memcmp(_lfversion, __ps2_klibinfo__ + 12, 4) != 0 &&
	    memcmp(_lfversion, _lf_wild, 4) != 0)
		r = memcmp(__ps2_klibinfo__ + 12, _lf_wild, 4) != 0;
	return r;
}

int sceSifLoadFileReset(void)
{
	_bind_check = -1;
	memset(_lfversion, 0, 4);
	return 0;
}

/* 2.4 diff-forward: the real logic moves here, gaining a `result`
 * out-parameter (the response's second word, previously discarded) --
 * sceSifLoadModuleBuffer/sceSifLoadStartModuleBuffer below are both
 * thin callers now. Confirmed via extracted-object diff. */
static int
_sceSifLoadModuleBuffer(const void *addr, int args, const char *argp,
			int *result)
{
	u_int *p;
	int r;
	u_int val, ret;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if (_lf_version() != 0)
		return -SCE_EVERSIONMISS;
	p = (u_int *)_senddata;
	*(u_int *)_senddata = (u_int)addr;
	if (argp == 0)
		goto noargs;
	if (args >= 253) {
		memcpy((u_char *)p + 260, argp, 252);
		p[1] = 252;
	} else {
		memcpy((u_char *)p + 260, argp, args);
		p[1] = args;
	}
	goto docall;
noargs:
	p[1] = 0;
docall:
	r = sceSifCallRpc(&cd, 6, 0, _senddata, 512, _senddata, 8, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	val = p[1];
	ret = *(u_int *)_senddata;
	*result = val;
	return ret;
}

/* New at 2.4, fno 7: same request shape as _sceSifLoadModuleBuffer
 * above (module id in place of a buffer address) -- SCE's own object
 * duplicates the whole function body rather than sharing it via a
 * parameter the way _sceSifLoadModule's fno already does; reproduced
 * as observed, not refactored into a shared helper. */
int
sceSifStopModule(int modid, int args, const char *argp, int *result)
{
	u_int *p;
	int r;
	u_int val, ret;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if (_lf_version() != 0)
		return -SCE_EVERSIONMISS;
	p = (u_int *)_senddata;
	*(u_int *)_senddata = (u_int)modid;
	if (argp == 0)
		goto noargs;
	if (args >= 253) {
		memcpy((u_char *)p + 260, argp, 252);
		p[1] = 252;
	} else {
		memcpy((u_char *)p + 260, argp, args);
		p[1] = args;
	}
	goto docall;
noargs:
	p[1] = 0;
docall:
	r = sceSifCallRpc(&cd, 7, 0, _senddata, 512, _senddata, 8, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	val = p[1];
	ret = *(u_int *)_senddata;
	*result = val;
	return ret;
}

/* New at 2.4, fno 8: a single-word request, same bind/version guard. */
int
sceSifUnloadModule(int modid)
{
	int r;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if (_lf_version() != 0)
		return -SCE_EVERSIONMISS;
	*(u_int *)_senddata = (u_int)modid;
	r = sceSifCallRpc(&cd, 8, 0, _senddata, 4, _senddata, 4, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	return *(u_int *)_senddata;
}

/* New at 2.4, fno 9: same name-in-the-buffer shape as
 * _sceSifLoadModule's path handling, minus the args/argp tail. */
int
sceSifSearchModuleByName(const char *modulename)
{
	int r;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if (_lf_version() != 0)
		return -SCE_EVERSIONMISS;
	strncpy((char *)_senddata + 8, modulename, 252);
	_senddata[259] = 0;
	r = sceSifCallRpc(&cd, 9, 0, _senddata, 512, _senddata, 4, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	return *(u_int *)_senddata;
}

/* New at 2.4, fno 10: same single-word request shape as
 * sceSifUnloadModule, an address instead of a module id. */
int
sceSifSearchModuleByAddress(const void *addr)
{
	int r;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if (_lf_version() != 0)
		return -SCE_EVERSIONMISS;
	*(u_int *)_senddata = (u_int)addr;
	r = sceSifCallRpc(&cd, 10, 0, _senddata, 4, _senddata, 4, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	return *(u_int *)_senddata;
}

int sceSifLoadModuleBuffer(const void *addr, int args, const char *argp)
{
	int dummy;

	return _sceSifLoadModuleBuffer(addr, args, argp, &dummy);
}

int sceSifLoadStartModuleBuffer(const void *addr, int args, const char *argp,
				int *result)
{
	return _sceSifLoadModuleBuffer(addr, args, argp, result);
}

/* 2.4 diff-forward: gains a `result` out-param (same offset+4-of-the-
 * response convention _sceSifLoadModuleBuffer above uses) and moves
 * `fno` to a 5th parameter to make room for it -- confirmed via
 * extracted-object diff (512B -> 552B) and the object's own register
 * convention for a 5th+ argument ($t0, same as sceSifCallRpc's own
 * >4-arg calls elsewhere in this tree). Both current callers still
 * pass fno 0; nothing in the object suggests another value is ever
 * used, but the parameter is real. */
static int _sceSifLoadModule(const char *path, int args, const char *argp,
                             int *result, int fno)
{
	int r;
	u_int val, ret;

	if (_lf_bind() < 0)
		return -SCE_EBINDMISS;
	if (_lf_version() != 0)
		return -SCE_EVERSIONMISS;
	strncpy((char *)_senddata + 8, path, 252);
	_senddata[259] = 0;
	if (argp == 0)
		goto noargs;
	if (args >= 253) {
		memcpy(_senddata + 260, argp, 252);
		*(u_int *)_senddata = 252;
	} else {
		memcpy(_senddata + 260, argp, args);
		*(u_int *)_senddata = args;
	}
	goto docall;
noargs:
	_senddata[260] = 0;
	*(u_int *)_senddata = 0;
docall:
	r = sceSifCallRpc(&cd, fno, 0, _senddata, 512, _senddata, 8, 0, 0);
	if (r < 0)
		return -SCE_ECALLMISS;
	val = *(u_int *)(_senddata + 4);
	ret = *(u_int *)_senddata;
	*result = val;
	return ret;
}

int sceSifLoadModule(const char *filename, int args, const char *argp)
{
	int dummy;

	return _sceSifLoadModule(filename, args, argp, &dummy, 0);
}

int sceSifLoadStartModule(const char *filename, int args, const char *argp,
			  int *result)
{
	return _sceSifLoadModule(filename, args, argp, result, 0);
}

static int _sceSifLoadElfPart(const char *name, const char *secname,
                              sceExecData *data, int fno)
{
	int r;
	u_int val;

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
	val = *(u_int *)_senddata;
	if (val == 0)
		return -SCE_ELOADMISS;
	data->epc = val;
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
