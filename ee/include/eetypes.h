/*
 * eetypes.h -- base types for the EE libraries.
 *
 * freesce replacement for the SDK header of the same name.  The SDK version
 * pulls in <sys/types.h> and leans on the BSD spellings (u_char, u_short,
 * u_int, u_long), where u_long is 64 bits because SCE's ee-gcc builds with
 * 64-bit longs.  We use the sized names instead, which say what they mean and
 * survive the move to a toolchain with a different long.
 *
 * That difference is the whole reason this file exists.  ps2dev's
 * mips64r5900el-ps2-elf-gcc targets the n32 ABI, where long is 32 bits, so a
 * header written in terms of u_long silently halves every 64-bit GS register
 * value.  Nothing here uses long or u_long, so both toolchains agree.
 *
 * Widths, on both SCE ee-gcc and ps2dev n32:
 *
 *	int        32     long long  64     pointer  32
 *	short      16     long       32/64  (never used here)
 *
 * NOTE: for full source-level compatibility with the SDK samples we will
 * eventually need the BSD names too, with u_long 64 bits wide.  That cannot
 * simply be typedef'd here on ps2dev: newlib's <sys/types.h> already defines
 * u_long as a 32-bit unsigned long, and the two definitions collide unless
 * the translation unit is compiled with -std=c99 or later (which sets
 * __STRICT_ANSI__ and hides newlib's BSD block).  Deferred on purpose.
 */

#ifndef _EETYPES_H_
#define _EETYPES_H_

/* Lets a consumer tell this header apart from Sony's, which offers u_long128
 * and nothing else — no sized types, and no <stdint.h> anywhere in that
 * toolchain. */
#define FREESCE_EETYPES 1

/*
 * Sized types come from <stdint.h>.  freesce supplies one for the toolchains
 * that have none — see include/stdint.h, which hands off with #include_next
 * on anything new enough to ship its own.  One place decides what int32_t is,
 * which is the whole point: `long` is 64 bits under ee-gcc and 32 under
 * ps2dev's n32, so no header here may name it.
 */
#include <stdint.h>

/* BSD spellings, which the SDK inherits from <sys/types.h> (u_long is
 * 64 bits there because SCE's ee-gcc builds with 64-bit long).  Guarded
 * on _SYS_TYPES_H so a real <sys/types.h> included earlier wins.  When
 * THIS header comes first, later <sys/types.h> includes are unaffected
 * and will still define the rest of their content. */
#ifndef _SYS_TYPES_H
typedef unsigned char      u_char;
typedef unsigned short     u_short;
typedef unsigned int       u_int;
typedef unsigned long      u_long;
#endif

/*
 * 128-bit types, for quadword loads/stores and the VIF/GIF FIFO registers.
 * There is no standard spelling for these; TI mode is how both gcc 2.x and
 * gcc 15 get a 16-byte integer on this target.  The SDK calls them long128
 * and u_long128.
 */
#ifdef __GNUC__
#ifndef __uint128_t_defined
#define __uint128_t_defined
typedef int          int128_t  __attribute__((mode(TI)));
typedef unsigned int uint128_t __attribute__((mode(TI)));
#endif
#ifndef __u_long128_defined
#define __u_long128_defined
typedef int          long128   __attribute__((mode(TI)));
typedef unsigned int u_long128 __attribute__((mode(TI)));
#endif
#endif

#ifndef NULL
#define NULL 0
#endif

#ifndef FALSE
#define FALSE 0
#endif

#ifndef TRUE
#define TRUE (!FALSE)
#endif

#endif /* _EETYPES_H_ */
