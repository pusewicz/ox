#ifndef OX_TYPES_H
#define OX_TYPES_H

#include <float.h>
#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef ptrdiff_t isize;
typedef size_t usize;
typedef uintptr_t uptr;
typedef float f32;
typedef double f64;

#define I8_MIN INT8_MIN
#define I8_MAX INT8_MAX
#define I16_MIN INT16_MIN
#define I16_MAX INT16_MAX
#define I32_MIN INT32_MIN
#define I32_MAX INT32_MAX
#define I64_MIN INT64_MIN
#define I64_MAX INT64_MAX
#define U8_MAX UINT8_MAX
#define U16_MAX UINT16_MAX
#define U32_MAX UINT32_MAX
#define U64_MAX UINT64_MAX
#define ISIZE_MIN PTRDIFF_MIN
#define ISIZE_MAX PTRDIFF_MAX
#define USIZE_MAX SIZE_MAX
#define F32_EPSILON FLT_EPSILON
#define F32_MAX FLT_MAX
#define F64_EPSILON DBL_EPSILON
#define F64_MAX DBL_MAX

static_assert(CHAR_BIT == 8);
static_assert(sizeof(i8) == 1);
static_assert(sizeof(i16) == 2);
static_assert(sizeof(i32) == 4);
static_assert(sizeof(i64) == 8);
static_assert(sizeof(u8) == 1);
static_assert(sizeof(u16) == 2);
static_assert(sizeof(u32) == 4);
static_assert(sizeof(u64) == 8);
static_assert(sizeof(isize) == sizeof(void *));
static_assert(sizeof(usize) == sizeof(void *));
static_assert(sizeof(uptr) == sizeof(void *));
static_assert(FLT_RADIX == 2);
static_assert(sizeof(f32) == 4);
static_assert(FLT_MANT_DIG == 24);
static_assert(FLT_MAX_EXP == 128);
static_assert(sizeof(f64) == 8);
static_assert(DBL_MANT_DIG == 53);
static_assert(DBL_MAX_EXP == 1024);

#define ox_countof(a)                                                                              \
  ((isize)((sizeof(a) / sizeof((a)[0])) +                                                          \
           (0 * sizeof(struct {                                                                    \
              static_assert(!__builtin_types_compatible_p(typeof(a), typeof(&(a)[0])),             \
                            "ox_countof needs an array");                                          \
              char ox_countof_array;                                                               \
            }))))

#define ox_sizeof(x) ((isize)sizeof(x))

#endif
