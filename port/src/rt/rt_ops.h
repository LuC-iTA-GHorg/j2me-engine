/*
 * rt_ops.h - Java arithmetic with exact JVM semantics and no undefined behavior in C: wrap-around on
 * 32/64-bit overflow, division and remainder (with the MIN / -1 case), shifts with masked counts, >>> and
 * arithmetic >> on negative values, float/double comparisons with NaN, float -> integer conversions.
 * Source: JVM specification (Java SE 8), chapter 6 (iadd, idiv, irem, ishr, iushr, f2i, fcmpl...). Reliability: certain.
 */
#ifndef J2ME_RT_OPS_H
#define J2ME_RT_OPS_H

#include "rt.h"

#include <math.h>

static inline jint rt_iadd(jint a, jint b) { return (jint)((uint32_t)a + (uint32_t)b); }
static inline jint rt_isub(jint a, jint b) { return (jint)((uint32_t)a - (uint32_t)b); }
static inline jint rt_imul(jint a, jint b) { return (jint)((uint32_t)a * (uint32_t)b); }
static inline jint rt_ineg(jint a) { return (jint)(0u - (uint32_t)a); }
static inline jint rt_ishl(jint a, jint n) { return (jint)((uint32_t)a << (n & 31)); }
static inline jint rt_iushr(jint a, jint n) { return (jint)((uint32_t)a >> (n & 31)); }

static inline jint rt_ishr(jint a, jint n)
{
	n &= 31;
	return a < 0 ? ~(jint)((uint32_t)~a >> n) : (jint)((uint32_t)a >> n);
}

static inline jlong rt_ladd(jlong a, jlong b) { return (jlong)((uint64_t)a + (uint64_t)b); }
static inline jlong rt_lsub(jlong a, jlong b) { return (jlong)((uint64_t)a - (uint64_t)b); }
static inline jlong rt_lmul(jlong a, jlong b) { return (jlong)((uint64_t)a * (uint64_t)b); }
static inline jlong rt_lneg(jlong a) { return (jlong)(0u - (uint64_t)a); }
static inline jlong rt_lshl(jlong a, jint n) { return (jlong)((uint64_t)a << (n & 63)); }
static inline jlong rt_lushr(jlong a, jint n) { return (jlong)((uint64_t)a >> (n & 63)); }

static inline jlong rt_lshr(jlong a, jint n)
{
	n &= 63;
	return a < 0 ? ~(jlong)((uint64_t)~a >> n) : (jlong)((uint64_t)a >> n);
}

/* Division and remainder: the caller checks the divisor first (rt_throw_div0 when it is 0). */
static inline jint rt_idiv(jint a, jint b) { return (b == -1) ? rt_ineg(a) : a / b; }
static inline jint rt_irem(jint a, jint b) { return (b == -1) ? 0 : a % b; }
static inline jlong rt_ldiv(jlong a, jlong b) { return (b == -1) ? rt_lneg(a) : a / b; }
static inline jlong rt_lrem(jlong a, jlong b) { return (b == -1) ? 0 : a % b; }

static inline jint rt_lcmp(jlong a, jlong b) { return (a > b) - (a < b); }

/* fcmpl / dcmpl give -1 on NaN, fcmpg / dcmpg give 1. */
static inline jint rt_fcmp(jdouble a, jdouble b, jint nan)
{
	if (a > b)
		return 1;
	if (a < b)
		return -1;
	if (a == b)
		return 0;
	return nan;
}

/* Narrowing of int values (i2b, i2c, i2s) without implementation-defined conversions. */
static inline jint rt_i2b(jint a) { return (jint)(((uint32_t)a & 0xFFu) ^ 0x80u) - 0x80; }
static inline jint rt_i2s(jint a) { return (jint)(((uint32_t)a & 0xFFFFu) ^ 0x8000u) - 0x8000; }
static inline jint rt_i2c(jint a) { return (jint)((uint32_t)a & 0xFFFFu); }
static inline jint rt_l2i(jlong a) { return (jint)(uint32_t)((uint64_t)a & 0xFFFFFFFFu); }

/* f2i, d2i, f2l, d2l: NaN gives 0, out of range values saturate. */
static inline jint rt_d2i(jdouble v)
{
	if (v != v)
		return 0;
	if (v >= 2147483647.0)
		return INT32_MAX;
	if (v <= -2147483648.0)
		return INT32_MIN;
	return (jint)v;
}

static inline jlong rt_d2l(jdouble v)
{
	if (v != v)
		return 0;
	if (v >= 9223372036854775807.0)
		return INT64_MAX;
	if (v <= -9223372036854775808.0)
		return INT64_MIN;
	return (jlong)v;
}

static inline jint rt_f2i(jfloat v) { return rt_d2i((jdouble)v); }
static inline jlong rt_f2l(jfloat v) { return rt_d2l((jdouble)v); }

static inline jfloat rt_frem(jfloat a, jfloat b) { return fmodf(a, b); }
static inline jdouble rt_drem(jdouble a, jdouble b) { return fmod(a, b); }

/* Bit patterns of float and double constants (used for NaN, infinities and -0.0). */
static inline jfloat rt_f32bits(uint32_t bits)
{
	union {
		uint32_t u;
		jfloat f;
	} v;
	v.u = bits;
	return v.f;
}

static inline jdouble rt_f64bits(uint64_t bits)
{
	union {
		uint64_t u;
		jdouble d;
	} v;
	v.u = bits;
	return v.d;
}

#endif
