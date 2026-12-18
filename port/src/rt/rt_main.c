/*
 * rt_main.c - start-up of a translated program: options, java.lang state, static roots of the translated
 * classes, interning of the string literals, then the entry (MIDlet launcher or static main for tests).
 * Options that the runtime does not know ("--name value") are kept for the platform layers (rt_option).
 * Reliability: certain.
 */
#include "rt_main.h"
#include "jio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_OPTIONS = 32 };

static jlong deadline;
static RtSleepHook inner_hook;
static struct { const char *name, *value; int used; } options[MAX_OPTIONS];
static int noptions;

static void deadline_hook(jlong ms)
{
	if (rt_time_millis() >= deadline) {
		fflush(stdout);
		fputs("j2me runtime: --run-ms time limit reached, exiting\n", stderr);
		exit(0);
	}
	inner_hook(ms);
}

static int keep_option(const char *name, const char *value)
{
	if (noptions == MAX_OPTIONS)
		return -1;
	options[noptions].name = name + 2;
	options[noptions].value = value;
	noptions++;
	return 0;
}

static int parse_options(int argc, char **argv)
{
	int have_jar = 0;
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--jar") == 0 && i + 1 < argc) {
			if (rt_resource_open(argv[++i]) != 0)
				return -1;
			have_jar = 1;
		} else if (strcmp(argv[i], "--run-ms") == 0 && i + 1 < argc) {
			deadline = rt_time_millis() + atoi(argv[++i]);
			inner_hook = rt_set_sleep_hook(deadline_hook);
		} else if (strncmp(argv[i], "--", 2) == 0 && argv[i][2] && i + 1 < argc) {
			if (keep_option(argv[i], argv[i + 1]) != 0)
				return -1;
			i++;
		} else {
			fprintf(stderr, "usage: %s [--jar <application.jar>] [--run-ms <milliseconds>] [--<option> <value>]...\n", argv[0]);
			return -1;
		}
	}
	/* without --jar: the JAR next to the executable (a game build puts the user's JAR there) */
	char path[1024];
	if (!have_jar && rt_platform_find_jar(path, sizeof path) == 0 && rt_resource_open(path) != 0)
		return -1;
	return 0;
}

const char *rt_option(const char *name)
{
	const char *v = NULL;
	for (int i = 0; i < noptions; i++)
		if (strcmp(options[i].name, name) == 0) {
			options[i].used = 1;
			v = options[i].value; /* the last one wins */
		}
	return v;
}

int rt_options_unused(void)
{
	int n = 0;
	for (int i = 0; i < noptions; i++)
		if (!options[i].used) {
			fprintf(stderr, "j2me runtime: unknown option --%s\n", options[i].name);
			n++;
		}
	return n;
}

int rt_main(int argc, char **argv, const RtProgram *p)
{
	if (parse_options(argc, argv) != 0)
		return 2;
	jl_init();
	rt_register_classes(p->classes, p->nclasses);
	rt_root_range(p->lits, p->nlits);
	for (int i = 0; i < p->nlits; i++) {
		jref s = rt_string_from_utf8(p->lit_text[i]);
		p->lits[i] = rt_intern(s);
	}
	int rc = p->run(p);
	fflush(stdout);
	return rc;
}

int rt_run_static_main(const RtProgram *p)
{
	RT_NATIVE_FRAME(F, r, 1, "rt_run_static_main");
	int rc = 1;
	if (rt_options_unused() == 0 && rt_init_class(p->main_class) == 0) {
		r[0] = rt_new_array(rt_array_of(&java_lang_String__class), 0);
		((void (*)(jref))p->entry)(r[0]);
		jl_thread_run_pending();
		rc = rt_exc ? 1 : 0;
	}
	if (rt_exc)
		rt_report_uncaught("thread \"main\"");
	rt_leave(&F);
	return rc;
}
