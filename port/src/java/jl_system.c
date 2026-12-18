/*
 * jl_system.c - java.lang.System, Runtime and Thread. Threads are cooperative: Thread.start() queues the
 * thread, which runs to the end on the native thread when the running code reaches Thread.sleep / yield, or
 * after MIDlet.startApp returns (the game loop of a MIDlet is such a thread). Thread.sleep calls a hook that
 * the MIDP layer replaces to pump events and paint. Design and limits: docs/ENGINE.md ("Threads").
 * Source: CLDC 1.1 API. Reliability: certain for the single game thread of a MIDlet; other uses: see the document.
 */
#include "jl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TH(o) ((struct java_lang_Thread *)(o))

jref java_lang_System__s_out, java_lang_System__s_err;
static jref pending;   /* Object[] of started threads not run yet */
static jint npending;
static jref current;   /* the thread whose run() is executing, or NULL */
static RtSleepHook sleep_hook = rt_platform_sleep;
static void (*pumps[4])(void); /* services run on the game thread at every sleep (media events) */
static int npumps;

jref jio_print_stream_new(int to_stderr);

void jl_init(void)
{
	rt_root_add(&java_lang_System__s_out);
	rt_root_add(&java_lang_System__s_err);
	rt_root_add(&pending);
	rt_root_add(&current);
	java_lang_System__s_out = jio_print_stream_new(0);
	java_lang_System__s_err = jio_print_stream_new(1);
	pending = rt_new_array(rt_array_of(&java_lang_Object__class), 8);
}

/* ---------------------------------------------------------------- System */

jlong java_lang_System_currentTimeMillis__(void) { return rt_time_millis(); }
void java_lang_System_gc__(void) { rt_gc(); }
jint java_lang_System_identityHashCode__Ljava_lang_Object_2(jref o) { return o ? rt_identity_hash(o) : 0; }

jref java_lang_System_getProperty__Ljava_lang_String_2(jref key)
{
	static const char *const props[][2] = {
		{"microedition.platform", "j2me-engine"}, {"microedition.encoding", "UTF-8"},
		{"microedition.configuration", "CLDC-1.1"}, {"microedition.profiles", "MIDP-2.0"}, {"microedition.locale", "en"},
	};
	if (rt_nchk(key))
		return NULL;
	char *k = rt_string_to_utf8(key);
	jref r = NULL;
	for (size_t i = 0; i < sizeof(props) / sizeof(props[0]) && !r; i++)
		if (strcmp(k, props[i][0]) == 0)
			r = rt_string_from_utf8(props[i][1]);
	free(k);
	return r;
}

void java_lang_System_arraycopy__Ljava_lang_Object_2ILjava_lang_Object_2II(jref src, jint sp, jref dst, jint dp, jint n)
{
	if (!src || !dst) {
		rt_throw_npe();
		return;
	}
	RtClass *a = src->cls, *b = dst->cls;
	if (!(a->flags & RT_CLS_ARRAY) || !(b->flags & RT_CLS_ARRAY) || (a->elem != b->elem)) {
		rt_throw_new(&java_lang_ArrayStoreException__class, "arraycopy: type mismatch");
		return;
	}
	if (sp < 0 || dp < 0 || n < 0 || sp > RT_ALEN(src) - n || dp > RT_ALEN(dst) - n) {
		char msg[96];
		snprintf(msg, sizeof(msg), "arraycopy: last source index %d out of bounds for length %d", sp + n, RT_ALEN(src));
		rt_throw_new(&java_lang_ArrayIndexOutOfBoundsException__class, msg);
		return;
	}
	if (a->elem == 'L' && a != b && !rt_is_assignable(a->component, b->component))
		for (jint i = 0; i < n; i++) {
			jref v = RT_ADATA(src, jref)[sp + i];
			if (v && !rt_instanceof(v, b->component)) {
				rt_throw_ase(v);
				return;
			}
			RT_ADATA(dst, jref)[dp + i] = v;
		}
	else
		memmove((char *)RT_ADATA(dst, char) + (size_t)dp * a->elem_size, (char *)RT_ADATA(src, char) + (size_t)sp * a->elem_size,
			(size_t)n * a->elem_size);
}

RtClass java_lang_System__class = {.name = "java/lang/System", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_FINAL,
	.size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};

/* ---------------------------------------------------------------- Runtime */

static jref runtime_instance;

jref java_lang_Runtime_getRuntime__(void)
{
	if (!runtime_instance) {
		rt_root_add(&runtime_instance);
		runtime_instance = rt_new(&java_lang_Runtime__class);
	}
	return runtime_instance;
}

jlong java_lang_Runtime_totalMemory__(jref self) { (void)self; return (jlong)rt_heap_bytes() + (16 << 20); }
jlong java_lang_Runtime_freeMemory__(jref self) { (void)self; return 16 << 20; }
void java_lang_Runtime_gc__(jref self) { (void)self; rt_gc(); }

static const RtMethod runtime_methods[] = {
	{"totalMemory", "()J", (RtFn)java_lang_Runtime_totalMemory__},
	{"freeMemory", "()J", (RtFn)java_lang_Runtime_freeMemory__},
	{"gc", "()V", (RtFn)java_lang_Runtime_gc__},
};

RtClass java_lang_Runtime__class = {.name = "java/lang/Runtime", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_lang_Object), .methods = runtime_methods, .nmethods = 3, .init_state = RT_INIT_DONE};

/* ---------------------------------------------------------------- Thread */

void rt_add_sleep_pump(void (*pump)(void))
{
	for (int i = 0; i < npumps; i++)
		if (pumps[i] == pump)
			return;
	if (npumps < (int)(sizeof(pumps) / sizeof(pumps[0])))
		pumps[npumps++] = pump;
}

RtSleepHook rt_set_sleep_hook(RtSleepHook hook)
{
	RtSleepHook old = sleep_hook;
	sleep_hook = hook ? hook : rt_platform_sleep;
	return old;
}

void java_lang_Thread__init__(jref self) { (void)self; }
void java_lang_Thread__init__Ljava_lang_Runnable_2(jref self, jref target) { TH(self)->target = target; }

void java_lang_Thread_run__(jref self)
{
	jref t = TH(self)->target;
	if (t)
		((void (*)(jref))rt_find_method(t->cls, "run", "()V"))(t);
}

void java_lang_Thread_start__(jref self)
{
	if (TH(self)->state != 0) {
		rt_throw_new(&java_lang_IllegalStateException__class, "thread already started");
		return;
	}
	if (npending == RT_ALEN(pending)) {
		jref bigger = rt_new_array(pending->cls, npending * 2);
		memcpy(RT_ADATA(bigger, jref), RT_ADATA(pending, jref), (size_t)npending * sizeof(jref));
		pending = bigger;
	}
	TH(self)->state = 1;
	RT_ADATA(pending, jref)[npending++] = self;
}

static void run_thread(jref t)
{
	RT_NATIVE_FRAME(F, r, 2, "Thread.run()V");
	r[0] = t;
	r[1] = current;
	current = t;
	TH(t)->state = 2;
	((void (*)(jref))rt_find_method(t->cls, "run", "()V"))(t);
	TH(t)->state = 3;
	if (rt_exc)
		rt_report_uncaught("thread");
	current = r[1];
	rt_leave(&F);
}

void jl_thread_run_pending(void)
{
	while (npending > 0) {
		jref t = RT_ADATA(pending, jref)[0];
		memmove(RT_ADATA(pending, jref), RT_ADATA(pending, jref) + 1, (size_t)(npending - 1) * sizeof(jref));
		RT_ADATA(pending, jref)[--npending] = NULL;
		run_thread(t);
	}
}

void rt_sleep(jlong ms)
{
	if (npending > 0)
		jl_thread_run_pending();
	for (int i = 0; i < npumps; i++)
		pumps[i]();
	sleep_hook(ms);
}

void java_lang_Thread_sleep__J(jlong ms) { rt_sleep(ms); }
void java_lang_Thread_yield__(void) { rt_sleep(0); }

void java_lang_Thread_join__(jref self)
{
	if (TH(self)->state == 1) {
		for (jint i = 0; i < npending; i++)
			if (RT_ADATA(pending, jref)[i] == self) {
				memmove(RT_ADATA(pending, jref) + i, RT_ADATA(pending, jref) + i + 1, (size_t)(npending - i - 1) * sizeof(jref));
				RT_ADATA(pending, jref)[--npending] = NULL;
				break;
			}
		run_thread(self);
	}
}

jint java_lang_Thread_isAlive__(jref self) { return TH(self)->state == 1 || TH(self)->state == 2; }
jref java_lang_Thread_currentThread__(void) { return current; }

static const RtMethod thread_methods[] = {
	{"run", "()V", (RtFn)java_lang_Thread_run__},
	{"start", "()V", (RtFn)java_lang_Thread_start__},
	{"join", "()V", (RtFn)java_lang_Thread_join__},
	{"isAlive", "()Z", (RtFn)java_lang_Thread_isAlive__},
};
static const uint16_t thread_refs[] = {offsetof(struct java_lang_Thread, target)};

RtClass java_lang_Thread__class = {.name = "java/lang/Thread", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_lang_Thread), .refs = thread_refs, .nrefs = 1,
	.methods = thread_methods, .nmethods = sizeof(thread_methods) / sizeof(thread_methods[0]), .init_state = RT_INIT_DONE};
