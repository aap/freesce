/*
 * stdint.h -- C99 sized integer types for the EE toolchains.
 *
 * freesce addition; the SDK has no such header and neither does any gcc old
 * enough to build for the EE the way Sony did.
 *
 * The reason this file exists is `long`.  It is 64 bits under SCE's ee-gcc
 * and under the natively-rebuilt ee-gcc 2.9, and 32 bits under ps2dev's
 * mips64r5900el-ps2-elf-gcc (n32).  Everything else agrees:
 *
 *	int 32   short 16   long long 64   pointer 32   long 64 or 32
 *
 * So `long` is the one type no header may use if it wants to mean the same
 * thing on both, and the sized names are the way out.  Nothing below names
 * `long` except uintptr_t's neighbours, which are pointer-sized (32) and
 * therefore `int`.
 *
 * Three toolchains, two paths:
 *
 *	ps2dev gcc 15    __GNUC__ 15, newlib has a real stdint.h  -> use it
 *	freesce ee-gcc   __GNUC__ 2,  no stdint.h anywhere        -> below
 *	SCE ee-gcc 3.2   __GNUC__ 3,  no stdint.h anywhere        -> below
 *
 * ee-gcc 2.9's <sys/types.h> puts its int8_t/int32_t/int64_t block behind
 * `#ifdef __MS_types__`, which is not defined for this target, so it
 * contributes no sized types and there is nothing here to collide with.
 * The per-type guards below are belt and braces for toolchains that do.
 */

#ifndef _FREESCE_STDINT_H_
#define _FREESCE_STDINT_H_

/* A toolchain new enough to ship its own; freesce/include sits ahead of it on
 * the search path, so hand off rather than shadow it.
 *
 * The test is the compiler, not __STDC_VERSION__: that says which language is
 * being compiled, not which headers the implementation ships. SCE's ee-gcc 3.2
 * sets it to 199901L under -std=gnu99 and still has no <stdint.h> anywhere,
 * so asking it to #include_next one is a hard error -- which is what any C99
 * consumer of these headers used to hit, while C++ ones sailed past. */
#if defined(__GNUC__) && __GNUC__ >= 4
#include_next <stdint.h>
#else

/* ---- exact width ---------------------------------------------------- */

#ifndef __int8_t_defined
#define __int8_t_defined
typedef signed char        int8_t;
#endif
#ifndef __uint8_t_defined
#define __uint8_t_defined
typedef unsigned char      uint8_t;
#endif
#ifndef __int16_t_defined
#define __int16_t_defined
typedef short              int16_t;
#endif
#ifndef __uint16_t_defined
#define __uint16_t_defined
typedef unsigned short     uint16_t;
#endif
#ifndef __int32_t_defined
#define __int32_t_defined
typedef int                int32_t;
#endif
#ifndef __uint32_t_defined
#define __uint32_t_defined
typedef unsigned int       uint32_t;
#endif
/* long long, not long: 64 bits on both ABIs, and it matches what newlib
 * picks for n32, so a struct laid out here is laid out the same there. */
#ifndef __int64_t_defined
#define __int64_t_defined
typedef long long          int64_t;
#endif
#ifndef __uint64_t_defined
#define __uint64_t_defined
typedef unsigned long long uint64_t;
#endif

/* ---- least / fast --------------------------------------------------- */

typedef int8_t   int_least8_t;    typedef uint8_t   uint_least8_t;
typedef int16_t  int_least16_t;   typedef uint16_t  uint_least16_t;
typedef int32_t  int_least32_t;   typedef uint32_t  uint_least32_t;
typedef int64_t  int_least64_t;   typedef uint64_t  uint_least64_t;

/* The EE is a 32-bit-register machine for ordinary integer work, so `fast`
 * is int for everything that fits in one. */
typedef int32_t  int_fast8_t;     typedef uint32_t  uint_fast8_t;
typedef int32_t  int_fast16_t;    typedef uint32_t  uint_fast16_t;
typedef int32_t  int_fast32_t;    typedef uint32_t  uint_fast32_t;
typedef int64_t  int_fast64_t;    typedef uint64_t  uint_fast64_t;

/* ---- pointer and maximum -------------------------------------------- */

#ifndef __intptr_t_defined
#define __intptr_t_defined
typedef int                intptr_t;
#endif
#ifndef __uintptr_t_defined
#define __uintptr_t_defined
typedef unsigned int       uintptr_t;
#endif

typedef int64_t            intmax_t;
typedef uint64_t           uintmax_t;

/* ---- limits ---------------------------------------------------------- */

#define INT8_MIN     (-128)
#define INT8_MAX       127
#define UINT8_MAX      255

#define INT16_MIN    (-32768)
#define INT16_MAX      32767
#define UINT16_MAX     65535

#define INT32_MIN    (-2147483647-1)
#define INT32_MAX      2147483647
#define UINT32_MAX     4294967295U

#define INT64_MIN    (-9223372036854775807LL-1)
#define INT64_MAX      9223372036854775807LL
#define UINT64_MAX     18446744073709551615ULL

#define INT_LEAST8_MIN   INT8_MIN
#define INT_LEAST8_MAX   INT8_MAX
#define UINT_LEAST8_MAX  UINT8_MAX
#define INT_LEAST16_MIN  INT16_MIN
#define INT_LEAST16_MAX  INT16_MAX
#define UINT_LEAST16_MAX UINT16_MAX
#define INT_LEAST32_MIN  INT32_MIN
#define INT_LEAST32_MAX  INT32_MAX
#define UINT_LEAST32_MAX UINT32_MAX
#define INT_LEAST64_MIN  INT64_MIN
#define INT_LEAST64_MAX  INT64_MAX
#define UINT_LEAST64_MAX UINT64_MAX

#define INT_FAST8_MIN    INT32_MIN
#define INT_FAST8_MAX    INT32_MAX
#define UINT_FAST8_MAX   UINT32_MAX
#define INT_FAST16_MIN   INT32_MIN
#define INT_FAST16_MAX   INT32_MAX
#define UINT_FAST16_MAX  UINT32_MAX
#define INT_FAST32_MIN   INT32_MIN
#define INT_FAST32_MAX   INT32_MAX
#define UINT_FAST32_MAX  UINT32_MAX
#define INT_FAST64_MIN   INT64_MIN
#define INT_FAST64_MAX   INT64_MAX
#define UINT_FAST64_MAX  UINT64_MAX

#define INTPTR_MIN   INT32_MIN
#define INTPTR_MAX   INT32_MAX
#define UINTPTR_MAX  UINT32_MAX

#define INTMAX_MIN   INT64_MIN
#define INTMAX_MAX   INT64_MAX
#define UINTMAX_MAX  UINT64_MAX

#define PTRDIFF_MIN  INT32_MIN
#define PTRDIFF_MAX  INT32_MAX
#define SIZE_MAX     UINT32_MAX

#define SIG_ATOMIC_MIN INT32_MIN
#define SIG_ATOMIC_MAX INT32_MAX

/* ee-gcc 2.9 has a 32-bit wchar_t and no wint_t of its own */
#ifndef WCHAR_MIN
#define WCHAR_MIN    INT32_MIN
#define WCHAR_MAX    INT32_MAX
#endif
#define WINT_MIN     INT32_MIN
#define WINT_MAX     INT32_MAX

/* ---- constant macros -------------------------------------------------- */

#define INT8_C(v)    (v)
#define UINT8_C(v)   (v ## U)
#define INT16_C(v)   (v)
#define UINT16_C(v)  (v ## U)
#define INT32_C(v)   (v)
#define UINT32_C(v)  (v ## U)
#define INT64_C(v)   (v ## LL)
#define UINT64_C(v)  (v ## ULL)
#define INTMAX_C(v)  INT64_C(v)
#define UINTMAX_C(v) UINT64_C(v)

#endif /* no toolchain stdint.h */
#endif /* _FREESCE_STDINT_H_ */
