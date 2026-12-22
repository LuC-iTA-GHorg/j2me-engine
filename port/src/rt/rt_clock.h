/*
 * rt_clock.h - the wall clock of the engine, the only one: System.currentTimeMillis, the platform loop, the mixer
 * without a sound card and the modification date of the record stores. It needs nothing else of the runtime.
 */
#ifndef J2ME_RT_CLOCK_H
#define J2ME_RT_CLOCK_H

#include <stdint.h>

/* Milliseconds since 1970 (UTC). */
int64_t rt_time_millis(void);

#endif
