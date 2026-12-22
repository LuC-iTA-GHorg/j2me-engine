/*
 * jl.h - java.lang (and the java.util / java.io pieces the runtime core needs): layouts of the system
 * classes implemented in C, String helpers for native code, exception classes, threads and time.
 * Native ABI: docs/ENGINE.md. Reliability: certain (own design; behavior from the CLDC 1.1 API).
 */
#ifndef J2ME_JL_H
#define J2ME_JL_H

#include "rt.h"
#include "rt_clock.h"

/* ---------------------------------------------------------------- layouts */

struct java_lang_String {
	struct java_lang_Object super;
	jint length;
	jint hash;     /* 0 until computed (as in Java) */
	jchar *chars;  /* right after the struct (rt_string_new), or into value */
	jref value;    /* char[] holding the chars of a String made with `new String(...)`, else NULL */
};

struct java_lang_StringBuffer {
	struct java_lang_Object super;
	jref value;    /* char[] */
	jint count;
};

struct java_lang_Throwable {
	struct java_lang_Object super;
	jref message;  /* String or NULL */
	char *trace;   /* "\tat Class.method(desc)\n" lines captured at construction (malloc'd) */
};

/* Exceptions share the Throwable layout; their structs exist so that game classes can extend them. */
#define RT_THROWABLE_LAYOUT(M) struct M { struct java_lang_Throwable super; };
RT_THROWABLE_LAYOUT(java_lang_Exception)
RT_THROWABLE_LAYOUT(java_lang_Error)
RT_THROWABLE_LAYOUT(java_lang_RuntimeException)
RT_THROWABLE_LAYOUT(java_lang_NullPointerException)
RT_THROWABLE_LAYOUT(java_lang_ArithmeticException)
RT_THROWABLE_LAYOUT(java_lang_ClassCastException)
RT_THROWABLE_LAYOUT(java_lang_IndexOutOfBoundsException)
RT_THROWABLE_LAYOUT(java_lang_ArrayIndexOutOfBoundsException)
RT_THROWABLE_LAYOUT(java_lang_StringIndexOutOfBoundsException)
RT_THROWABLE_LAYOUT(java_lang_NegativeArraySizeException)
RT_THROWABLE_LAYOUT(java_lang_ArrayStoreException)
RT_THROWABLE_LAYOUT(java_lang_IllegalArgumentException)
RT_THROWABLE_LAYOUT(java_lang_NumberFormatException)
RT_THROWABLE_LAYOUT(java_lang_IllegalStateException)
RT_THROWABLE_LAYOUT(java_lang_SecurityException)
RT_THROWABLE_LAYOUT(java_lang_InterruptedException)
RT_THROWABLE_LAYOUT(java_lang_NoClassDefFoundError)
RT_THROWABLE_LAYOUT(java_lang_OutOfMemoryError)
RT_THROWABLE_LAYOUT(java_io_IOException)
RT_THROWABLE_LAYOUT(java_io_EOFException)

struct java_lang_Thread {
	struct java_lang_Object super;
	jref target;   /* Runnable or NULL */
	jint state;    /* 0 new, 1 started (pending), 2 running, 3 finished */
};

struct java_lang_Class {
	struct java_lang_Object super;
	RtClass *of;
	jref name;     /* String, made on first getName() */
};

struct java_lang_Integer {
	struct java_lang_Object super;
	jint value;
};

struct java_util_Timer {
	struct java_lang_Object super;
	jint cancelled;
};

/* java.util.TimerTask: game classes extend it. */
struct java_util_TimerTask {
	struct java_lang_Object super;
	jref timer, next_task; /* its Timer, and the list of scheduled tasks */
	jlong time, period, last; /* ms: next run, period (0: once), planned time of the last run */
	jint state, fixed_rate;
};

#define RT_STR_LEN(s) (((struct java_lang_String *)(s))->length)
#define RT_STR_CHARS(s) (((struct java_lang_String *)(s))->chars)

/* ---------------------------------------------------------------- classes */

extern RtClass java_lang_String__class, java_lang_StringBuffer__class, java_lang_Class__class, java_lang_Integer__class;
extern RtClass java_lang_Thread__class, java_lang_Runnable__class, java_lang_Math__class, java_lang_System__class;
extern RtClass java_lang_Throwable__class, java_lang_Exception__class, java_lang_Error__class, java_lang_RuntimeException__class;
extern RtClass java_lang_NullPointerException__class, java_lang_ArithmeticException__class, java_lang_ClassCastException__class;
extern RtClass java_lang_IndexOutOfBoundsException__class, java_lang_ArrayIndexOutOfBoundsException__class;
extern RtClass java_lang_StringIndexOutOfBoundsException__class, java_lang_NegativeArraySizeException__class;
extern RtClass java_lang_ArrayStoreException__class, java_lang_IllegalArgumentException__class;
extern RtClass java_lang_NumberFormatException__class, java_lang_IllegalStateException__class;
extern RtClass java_lang_InterruptedException__class, java_lang_NoClassDefFoundError__class;
extern RtClass java_lang_OutOfMemoryError__class, java_lang_SecurityException__class;
extern RtClass java_io_IOException__class, java_io_EOFException__class;

/* ---------------------------------------------------------------- strings (rt_string.c) */

jref rt_string_new(jint len);                         /* chars zeroed, to be filled by the caller */
jref rt_string_from_chars(const jchar *chars, jint len);
jref rt_string_from_utf8(const char *s);              /* UTF-8 or modified UTF-8, NUL-terminated */
jref rt_string_from_mutf8(const char *s, size_t n);   /* n bytes of (modified) UTF-8 */
char *rt_string_to_utf8(jref s);                      /* malloc'd UTF-8; "null" for NULL */
char *rt_string_to_utf8_n(jref s, size_t *size);      /* the same, *size = its bytes (U+0000 included) */
jref rt_intern(jref s);                               /* the canonical String with the same chars */
jint rt_string_hash(jref s);
int rt_string_equals(jref a, jref b);                 /* both non-null */
jref rt_string_of_int(jint v, int radix);

/* ---------------------------------------------------------------- objects and exceptions */

jint rt_identity_hash(jref obj);
jint rt_hash_code(jref obj);                          /* virtual hashCode() */
int rt_equals(jref a, jref b);                        /* virtual a.equals(b); a non-null */
jref rt_class_object(RtClass *cls);                   /* java.lang.Class instance */
char *rt_class_dotted_name(const RtClass *cls);       /* "java.lang.String" (malloc'd) */
void rt_throwable_fill(jref t);                       /* captures the stack trace from the frames */
void java_lang_Throwable__init__(jref self);
void java_lang_Throwable__init__Ljava_lang_String_2(jref self, jref msg);

/* Defines an exception class M##__class (Throwable layout) and its two constructors, which subclasses written
 * in Java call with invokespecial. */
#define RT_EXCEPTION_CLASS(M, NAME, SUPER)                                                               \
	RtClass M##__class = {.name = NAME, .super = &SUPER##__class, .flags = RT_ACC_PUBLIC,             \
		.size = sizeof(struct java_lang_Throwable), .init_state = RT_INIT_DONE};                       \
	void M##__init__(jref self) { java_lang_Throwable__init__(self); }                               \
	void M##__init__Ljava_lang_String_2(jref self, jref m) { java_lang_Throwable__init__Ljava_lang_String_2(self, m); }
void jl_throwable_print(jref t);                      /* printStackTrace() on stderr */

/* ---------------------------------------------------------------- system (jl_system.c, rt_platform.c) */

void jl_init(void);                                   /* System.out and other static state */
void rt_platform_sleep(jlong ms);
/* Called by Thread.sleep / Thread.yield: the MIDP layer installs a hook that pumps events and paints. The
 * previous hook is returned so that the new one can chain to it; NULL restores the plain platform sleep. */
typedef void (*RtSleepHook)(jlong ms);
RtSleepHook rt_set_sleep_hook(RtSleepHook hook);
/* Path of the first *.jar in the folder of the executable (Windows); 0 when found, -1 otherwise. */
int rt_platform_find_jar(char *path, size_t size);
/* Registers a service that Thread.sleep / Thread.yield run, on the calling (game) thread, before the sleep hook. */
void rt_add_sleep_pump(void (*pump)(void));
void rt_sleep(jlong ms);
/* Runs the threads started with Thread.start() that have not run yet (cooperative, one at a time). */
void jl_thread_run_pending(void);
int jl_timer_used(void);                              /* a task was scheduled on a java.util.Timer (ju_timer.c) */
void rt_print_utf8(int to_stderr, const char *s);

#endif
