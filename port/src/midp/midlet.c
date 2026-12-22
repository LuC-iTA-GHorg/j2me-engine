/*
 * midlet.c - javax.microedition.midlet.MIDlet and the launcher of a translated MIDlet: construct the main
 * class, startApp(), run the threads it started (the game loop), keep cycling the platform loop while the MIDlet lives
 * on events (Display.callSerially Runnables, a Timer, a high-level screen), destroyApp(true) unless the MIDlet already
 * called notifyDestroyed(). Source: MIDP 2.0 API (MIDlet life cycle, Display.callSerially).
 * Reliability: certain.
 */
#include "midp.h"
#include "rt_main.h"

#define MID(o) ((struct javax_microedition_midlet_MIDlet *)(o))

void javax_microedition_midlet_MIDlet__init__(jref self) { (void)self; }
void javax_microedition_midlet_MIDlet_notifyDestroyed__(jref self) { MID(self)->destroyed = 1; }
void javax_microedition_midlet_MIDlet_notifyPaused__(jref self) { (void)self; }
void javax_microedition_midlet_MIDlet_resumeRequest__(jref self) { (void)self; }

jref javax_microedition_midlet_MIDlet_getAppProperty__Ljava_lang_String_2(jref self, jref key)
{
	(void)self;
	(void)key;
	return NULL;
}

jint javax_microedition_midlet_MIDlet_platformRequest__Ljava_lang_String_2(jref self, jref url)
{
	(void)self;
	(void)url;
	return 0;
}

#define M(n, d, f) {n, d, (RtFn)f}
static const RtMethod midlet_methods[] = {
	M("notifyDestroyed", "()V", javax_microedition_midlet_MIDlet_notifyDestroyed__),
	M("notifyPaused", "()V", javax_microedition_midlet_MIDlet_notifyPaused__),
	M("resumeRequest", "()V", javax_microedition_midlet_MIDlet_resumeRequest__),
	M("getAppProperty", "(Ljava/lang/String;)Ljava/lang/String;", javax_microedition_midlet_MIDlet_getAppProperty__Ljava_lang_String_2),
	M("platformRequest", "(Ljava/lang/String;)Z", javax_microedition_midlet_MIDlet_platformRequest__Ljava_lang_String_2),
};

RtClass javax_microedition_midlet_MIDlet__class = {
	.name = "javax/microedition/midlet/MIDlet", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.size = sizeof(struct javax_microedition_midlet_MIDlet), .methods = midlet_methods,
	.nmethods = sizeof(midlet_methods) / sizeof(midlet_methods[0]), .init_state = RT_INIT_DONE,
};

/* Calls a ()V or (Z)V life cycle method; returns 1 when it threw. */
static int call_life(jref m, const char *name, const char *desc)
{
	RtFn fn = rt_find_method(m->cls, name, desc);
	if (!fn)
		rt_fatal("the MIDlet class %s has no %s%s", m->cls->name, name, desc);
	if (desc[1] == 'Z')
		((void (*)(jref, jint))fn)(m, 1);
	else
		((void (*)(jref))fn)(m);
	if (!rt_exc)
		return 0;
	rt_report_uncaught(name);
	return 1;
}

int midp_run_midlet(const RtProgram *p)
{
	RT_NATIVE_FRAME(F, r, 1, "midp_run_midlet");
	int rc = 1;
	if (!rt_is_assignable(p->main_class, &javax_microedition_midlet_MIDlet__class))
		rt_fatal("%s is not a MIDlet", p->main_class->name);
	if (midp_platform_init() != 0) {
		rt_leave(&F);
		return 2;
	}
	if (rt_init_class(p->main_class)) {
		rt_report_uncaught("static initializer");
		goto done;
	}
	r[0] = rt_new(p->main_class);
	midp_platform_midlet(r[0]);
	((void (*)(jref))p->entry)(r[0]);
	if (rt_exc) {
		rt_report_uncaught("MIDlet constructor");
		goto done;
	}
	if (call_life(r[0], "startApp", "()V") == 0) {
		jl_thread_run_pending();
		for (int ms; !MID(r[0])->destroyed && (ms = midp_platform_waiting_ms()) >= 0;)
			rt_sleep(ms); /* the event thread: callSerially Runnables, Timer tasks, keys of a List or a Form */
		if (!MID(r[0])->destroyed)
			call_life(r[0], "destroyApp", "(Z)V");
		rc = 0;
	}
done:
	midp_platform_quit();
	rt_leave(&F);
	return rc;
}
