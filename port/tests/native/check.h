/*
 * check.h - a minimal check macro for the native test programs: counts failures, prints each one with its line.
 * Reliability: certain.
 */
#ifndef J2ME_TEST_CHECK_H
#define J2ME_TEST_CHECK_H

#include <stdio.h>

static int checks_run, checks_failed;

#define CHECK(cond)                                                              \
	do {                                                                         \
		checks_run++;                                                            \
		if (!(cond)) {                                                           \
			checks_failed++;                                                     \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);               \
		}                                                                        \
	} while (0)

#define CHECK_EQ(a, b)                                                                                  \
	do {                                                                                                \
		long long va_ = (long long)(a), vb_ = (long long)(b);                                           \
		checks_run++;                                                                                   \
		if (va_ != vb_) {                                                                               \
			checks_failed++;                                                                            \
			printf("FAIL %s:%d: %s == %s (%lld != %lld)\n", __FILE__, __LINE__, #a, #b, va_, vb_);      \
		}                                                                                               \
	} while (0)

static int checks_report(const char *name)
{
	printf("%s: %d checks, %d failed\n", name, checks_run, checks_failed);
	return checks_failed ? 1 : 0;
}

#endif
