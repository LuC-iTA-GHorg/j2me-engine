/*
 * rt_main.h - the program description that j2c writes in j2c_entry.c, and the start-up of the runtime.
 * Reliability: certain (own design, docs/ENGINE.md).
 */
#ifndef J2ME_RT_MAIN_H
#define J2ME_RT_MAIN_H

#include "rt.h"

typedef struct RtProgram {
	RtClass *const *classes;      /* translated classes (static roots, class list) */
	int nclasses;
	jref *lits;                   /* string literals, interned at start-up */
	const char *const *lit_text;  /* their modified UTF-8 text */
	int nlits;
	RtClass *main_class;
	RtFn entry;                   /* MIDlet: the no-argument constructor; tests: static main(String[]) */
	int (*run)(const struct RtProgram *p);
} RtProgram;

/* Options: --jar <file> (resources of the application), --run-ms <n> (exit after n ms of wall-clock time,
 * checked at Thread.sleep: for headless tests). Returns the process exit code. */
int rt_main(int argc, char **argv, const RtProgram *p);
/* Other options "--name value" are kept for the platform layers: rt_option returns the value (the last one if
 * repeated) or NULL, and marks it used; rt_options_unused prints the options nobody asked for and counts them. */
const char *rt_option(const char *name);
int rt_options_unused(void);
int rt_run_static_main(const RtProgram *p);
int midp_run_midlet(const RtProgram *p);

#endif
