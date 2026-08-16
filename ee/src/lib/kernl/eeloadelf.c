/* eeloadelf.c -- 1.0 EE-side ELF loader (libkernl member eeloadelf.o).
 *
 * sceSifLoadElf: the single-function ELF-load RPC front end.  Binds
 * the IOP loadelf server (0x80000004) once (_le_bind flag), packs
 * the path (256-char cap, NUL at +259) behind a pointer word in
 * _le_data, sends fno 7, and copies the 2-word result back.
 *
 * Reversed from DTL-S12000 libkernl.a(eeloadelf.o); built with
 * 2.9-ee-990721 (make kernl-check).
 */
#include "devtab.h"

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

extern int printf(const char *, ...);
extern int sceSifBindRpc(struct SifClient *, int, int);
extern int sceSifCallRpc(struct SifClient *, int, int, void *, int,
                         void *, int, void *, void *);

static int _le_bind = -1;
static u_char _le_data[264];	/* [0..3]=ptr word [4..259]=path [..]=.. */
static struct SifClient cd;

int sceSifLoadElf(const u_char *path, u_int *result)
{
	int r, i;
	u_char c;

	if (_le_bind < 0) {
		goto l_bind;
	l_delay:
		{
			int j;

			for (j = 0x100000; j != -1; j--)
				;
		}
	l_bind:
		r = sceSifBindRpc(&cd, 0x80000004, 0);
		if (r < 0) {
			printf("bind errr\n");
			for (;;)
				;
		}
		if (cd.server == 0)
			goto l_delay;
		_le_bind = 0;
	}
	i = 0;
	c = path[0];
	if (c != 0) {
		_le_data[4] = c;
		do {
			i++;
			if (i >= 256)
				break;
			c = path[i];
			_le_data[4 + i] = c;
		} while (c != 0);
	}
	if (i == 256) {
		i = 255;
		_le_data[259] = 0;
	}
	*(u_int *)_le_data = (u_int)_le_data;
	r = sceSifCallRpc(&cd, 7, 0, _le_data, i + 5, _le_data, 16, 0, 0);
	if (r < 0 || *(u_int *)_le_data == 0)
		return -1;
	result[0] = *(u_int *)_le_data;
	result[1] = *(u_int *)(_le_data + 4);
	return 0;
}
