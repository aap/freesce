/* klibinfo20.c -- freesce-internal link shim, NOT an SDK archive member.
 *
 * eeloadfile.o (2.0) references `__ps2_klibinfo__` as an external
 * symbol: a real DTL-S12010 klib.o export, 16 bytes, content
 * "PsIIlibkernl2000" (confirmed against the reference object).
 * `_lf_version()` compares its trailing 4 bytes ("2000") against the
 * IOP loadfile.irx server's version reply to gate module loading.
 *
 * freesce's own klib.c stays 1.0-vintage for this milestone
 * (LIBKERNL-PLAN.md's minimal eeloadfile.o-only step), so it does not
 * define this symbol. Rather than blur that file's vintage, the
 * definition lives here instead -- move it into klib.c (and delete
 * this file) if/when a full 2.0 klib rebuild happens.
 */
char __ps2_klibinfo__[16] = "PsIIlibkernl2000";
