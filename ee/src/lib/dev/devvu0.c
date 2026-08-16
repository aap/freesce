/*
 * devvu0.c -- dev-mode VU0 control (libdev member devvu0.o).
 *
 * The dev COP2 registers used here: 26 = TPC read, 27 = TPC write,
 * 28 = control (bit0 pause, bit1 reset, bit2 DBIT, bit3 TBIT),
 * 29 = status.  sceDevVu0Sync() maps the status bits to
 * 0 idle / 1 / 2 / 3 / 4 running; Pause acts on 4, Continue on 1-3.
 * GetCnd/PutCnd move the whole register file (vf0-31 via sqc2/lqc2,
 * status/mac/clipping/r/i/q and vi0-15).  COP2 regs saved: GetCnd
 * reads 16,17,18,20,21,22 (skips 19); PutCnd writes 16,18,20,21,22
 * (skips 17 and 19).
 *
 * Reconstructed from the 3.0.3 reference libdev.a.  The 2.4 member's
 * sceDevVu0GetCnd is a DIFFERENT function (224B, no vf dump -- it
 * writes only the control block at struct offsets 512..567), while
 * its PutCnd is the same 364B/32-lqc2 shape; freesce reconstructs
 * the 3.0.3 (and TOOL diag corpus) shape.  sceDevVu0CheckBusy is
 * local (t) in both references and absent from the erx table.
 */
#include <devvu0.h>

/* COP2 dev register access, no-interlock flavour (as the reference).
 * cpp-stringized: the 2.9 compiler cannot constant-fold an "i"
 * operand from a helper parameter. */
#define cfc2_ni(rd) ({ uint32_t v; \
	__asm__("cfc2.ni %0, $" #rd : "=r"(v)); v; })
#define ctc2_ni(rd, v) \
	__asm__("ctc2.ni %0, $" #rd : : "r"(v))

static int sceDevVu0CheckBusy(void)
{
	return (cfc2_ni(29) & 0xf) == 1;
}

void sceDevVu0Reset(void)
{
	ctc2_ni(28, cfc2_ni(28) | 2);
}

static int sceDevVu0Sync(void)
{
	uint32_t v = cfc2_ni(29);

	if (v & 0x2)
		return 1;
	if (v & 0x4)
		return 2;
	if (v & 0x8)
		return 3;
	return (v & 0x1) << 2;
}

int sceDevVu0Pause(void)
{
	int r = 0;

	switch (sceDevVu0Sync()) {
	case 0:
		r = 1;
		break;
	case 1:
	case 2:
		break;
	case 3:
		r = 1;
		break;
	case 4:
		ctc2_ni(28, cfc2_ni(28) | 1);
		r = 1;
		break;
	default:
		break;
	}
	return r;
}

int sceDevVu0Continue(void)
{
	int r = sceDevVu0Sync();
	int ret = 0;

	if (r > 0 && r < 4) {
		ret = 1;
		sceDevVu0Exec(sceDevVu0GetTpc());
	}
	return ret;
}

void sceDevVu0PutDBit(int bit)
{
	uint32_t v = cfc2_ni(28);

	if (bit == 1)
		v |= 4;
	else
		v &= 0xfffffffb;
	ctc2_ni(28, v);
}

void sceDevVu0PutTBit(int bit)
{
	uint32_t v = cfc2_ni(28);

	if (bit == 1)
		v |= 8;
	else
		v &= 0xfffffff7;
	ctc2_ni(28, v);
}

int sceDevVu0GetDBit(void)
{
	return (cfc2_ni(28) >> 2) & 1;
}

int sceDevVu0GetTBit(void)
{
	return (cfc2_ni(28) >> 3) & 1;
}

void sceDevVu0Exec(uint16_t addr)
{
	__asm__("ctc2.ni %0, $27" : : "r"((uint32_t)addr & 0xffff));
	__asm__("vcallmsr vi27");
}

uint16_t sceDevVu0GetTpc(void)
{
	return cfc2_ni(26) & 0xffff;
}

#define DEV_SQC2(n, off) __asm__("sqc2 vf" #n ", " #off "(%0)" : : "r"(cnd))
#define DEV_LQC2(n, off) __asm__("lqc2 vf" #n ", " #off "(%0)" : : "r"(cnd))

int sceDevVu0GetCnd(sceDevVu0Cnd *cnd)
{
	if (sceDevVu0CheckBusy())
		return 0;
	DEV_SQC2(0, 0);   DEV_SQC2(1, 16);  DEV_SQC2(2, 32);  DEV_SQC2(3, 48);
	DEV_SQC2(4, 64);  DEV_SQC2(5, 80);  DEV_SQC2(6, 96);  DEV_SQC2(7, 112);
	DEV_SQC2(8, 128); DEV_SQC2(9, 144); DEV_SQC2(10, 160); DEV_SQC2(11, 176);
	DEV_SQC2(12, 192); DEV_SQC2(13, 208); DEV_SQC2(14, 224); DEV_SQC2(15, 240);
	DEV_SQC2(16, 256); DEV_SQC2(17, 272); DEV_SQC2(18, 288); DEV_SQC2(19, 304);
	DEV_SQC2(20, 320); DEV_SQC2(21, 336); DEV_SQC2(22, 352); DEV_SQC2(23, 368);
	DEV_SQC2(24, 384); DEV_SQC2(25, 400); DEV_SQC2(26, 416); DEV_SQC2(27, 432);
	DEV_SQC2(28, 448); DEV_SQC2(29, 464); DEV_SQC2(30, 480); DEV_SQC2(31, 496);
	cnd->status = cfc2_ni(16);
	cnd->mac = cfc2_ni(17);
	cnd->clipping = cfc2_ni(18);
	cnd->r = cfc2_ni(20);
	cnd->i = cfc2_ni(21);
	cnd->q = cfc2_ni(22);
	cnd->vi[0] = cfc2_ni(0);
	cnd->vi[1] = cfc2_ni(1);
	cnd->vi[2] = cfc2_ni(2);
	cnd->vi[3] = cfc2_ni(3);
	cnd->vi[4] = cfc2_ni(4);
	cnd->vi[5] = cfc2_ni(5);
	cnd->vi[6] = cfc2_ni(6);
	cnd->vi[7] = cfc2_ni(7);
	cnd->vi[8] = cfc2_ni(8);
	cnd->vi[9] = cfc2_ni(9);
	cnd->vi[10] = cfc2_ni(10);
	cnd->vi[11] = cfc2_ni(11);
	cnd->vi[12] = cfc2_ni(12);
	cnd->vi[13] = cfc2_ni(13);
	cnd->vi[14] = cfc2_ni(14);
	cnd->vi[15] = cfc2_ni(15);
	return 1;
}

int sceDevVu0PutCnd(sceDevVu0Cnd *cnd)
{
	if (sceDevVu0CheckBusy())
		return 0;
	DEV_LQC2(0, 0);   DEV_LQC2(1, 16);  DEV_LQC2(2, 32);  DEV_LQC2(3, 48);
	DEV_LQC2(4, 64);  DEV_LQC2(5, 80);  DEV_LQC2(6, 96);  DEV_LQC2(7, 112);
	DEV_LQC2(8, 128); DEV_LQC2(9, 144); DEV_LQC2(10, 160); DEV_LQC2(11, 176);
	DEV_LQC2(12, 192); DEV_LQC2(13, 208); DEV_LQC2(14, 224); DEV_LQC2(15, 240);
	DEV_LQC2(16, 256); DEV_LQC2(17, 272); DEV_LQC2(18, 288); DEV_LQC2(19, 304);
	DEV_LQC2(20, 320); DEV_LQC2(21, 336); DEV_LQC2(22, 352); DEV_LQC2(23, 368);
	DEV_LQC2(24, 384); DEV_LQC2(25, 400); DEV_LQC2(26, 416); DEV_LQC2(27, 432);
	DEV_LQC2(28, 448); DEV_LQC2(29, 464); DEV_LQC2(30, 480); DEV_LQC2(31, 496);
	ctc2_ni(16, cnd->status);
	ctc2_ni(18, cnd->clipping);
	ctc2_ni(20, cnd->r);
	ctc2_ni(21, cnd->i);
	ctc2_ni(22, cnd->q);
	ctc2_ni(0, cnd->vi[0]);
	ctc2_ni(1, cnd->vi[1]);
	ctc2_ni(2, cnd->vi[2]);
	ctc2_ni(3, cnd->vi[3]);
	ctc2_ni(4, cnd->vi[4]);
	ctc2_ni(5, cnd->vi[5]);
	ctc2_ni(6, cnd->vi[6]);
	ctc2_ni(7, cnd->vi[7]);
	ctc2_ni(8, cnd->vi[8]);
	ctc2_ni(9, cnd->vi[9]);
	ctc2_ni(10, cnd->vi[10]);
	ctc2_ni(11, cnd->vi[11]);
	ctc2_ni(12, cnd->vi[12]);
	ctc2_ni(13, cnd->vi[13]);
	ctc2_ni(14, cnd->vi[14]);
	ctc2_ni(15, cnd->vi[15]);
	return 1;
}
