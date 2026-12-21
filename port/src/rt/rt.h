/*
 * rt.h - core of the Java runtime: value types, object and class layout, GC frames, pending exception,
 * virtual dispatch. This is the ABI shared by the translated code (port/tools/j2c) and by the native
 * modules that implement system classes. Described in docs/ENGINE.md. Reliability: certain (own design).
 */
#ifndef J2ME_RT_H
#define J2ME_RT_H

#include <stddef.h>
#include <stdint.h>

typedef int32_t jint;
typedef int64_t jlong;
typedef float jfloat;
typedef double jdouble;
typedef uint16_t jchar;

typedef struct RtObject *jref;
typedef struct RtClass RtClass;
typedef void (*RtFn)(void);

/* ---------------------------------------------------------------- objects and arrays */

/* Header of every object. Instance fields follow (see the struct of each class). */
struct RtObject {
	RtClass *cls;
	struct RtObject *gc_next; /* list of all objects, for the sweep */
	uint32_t gc_mark;
	uint32_t gc_size;         /* bytes of the allocation, for the statistics */
};

/* Arrays: the elements start right after this struct (offset 32, 8-byte aligned). */
typedef struct {
	struct RtObject hdr;
	jint length;
	jint pad;
} RtArray;

#define RT_ALEN(a) (((RtArray *)(a))->length)
#define RT_ADATA(a, T) ((T *)((char *)(a) + sizeof(RtArray)))

/* java.lang.Object has no fields: every class struct starts with the struct of its superclass. */
struct java_lang_Object {
	struct RtObject hdr;
};

/* ---------------------------------------------------------------- classes */

typedef struct {
	const char *name; /* e.g. "paint" */
	const char *desc; /* e.g. "(Ljavax/microedition/lcdui/Graphics;)V" */
	RtFn fn;          /* function with the C signature of desc (see docs/ENGINE.md) */
} RtMethod;

enum {
	RT_ACC_PUBLIC = 0x0001,
	RT_ACC_FINAL = 0x0010,
	RT_ACC_INTERFACE = 0x0200,
	RT_ACC_ABSTRACT = 0x0400,
	RT_CLS_ARRAY = 0x4000,
	RT_CLS_PRIMITIVE = 0x8000
};

enum { RT_INIT_NONE, RT_INIT_RUNNING, RT_INIT_DONE, RT_INIT_FAILED };

struct RtClass {
	const char *name;              /* internal name: "java/lang/String", "[I", "I" */
	RtClass *super;                /* NULL for java/lang/Object, interfaces and primitives */
	RtClass *const *interfaces;    /* directly implemented (or extended) interfaces */
	uint16_t ninterfaces;
	uint16_t flags;                /* RT_ACC_* and RT_CLS_* */
	uint32_t size;                 /* instance size in bytes (header included) */
	const uint16_t *refs;          /* offsets of the reference fields declared by this class */
	uint16_t nrefs;
	uint16_t nmethods;
	const RtMethod *methods;       /* virtual methods declared by this class */
	jref *const *statics;          /* addresses of the static reference fields of this class */
	uint16_t nstatics;
	int init_state;                /* RT_INIT_*: static initialization, on first use */
	void (*init)(void);            /* static initializer driver (constants, then <clinit>), or NULL */
	void (*finalize)(jref obj);    /* native cleanup when the GC frees an instance, or NULL */
	/* filled at run time */
	RtClass *component;            /* arrays: element class (a primitive pseudo-class for "[I") */
	RtClass *array_class;          /* the class of arrays of this class, made on first use */
	jref class_object;             /* the java.lang.Class instance, made on first use */
	uint8_t elem_size;             /* arrays: bytes per element */
	char elem;                     /* arrays: 'Z','B','C','S','I','J','F','D' or 'L' (references) */
};

/* Primitive pseudo-classes, used as components of primitive arrays. */
extern RtClass rt_prim_Z, rt_prim_B, rt_prim_C, rt_prim_S, rt_prim_I, rt_prim_J, rt_prim_F, rt_prim_D;
extern RtClass java_lang_Object__class;

/* ---------------------------------------------------------------- GC frames (explicit roots) */

/* Every translated method (and every native that keeps references across an allocation) links a frame
 * that lists its reference slots: the collector marks from these frames, the static fields and the
 * global roots. */
typedef struct RtFrame {
	struct RtFrame *prev;
	jref *l, *s;          /* reference locals and reference stack slots */
	uint16_t nl, ns;
	const char *where;    /* "Class.method(desc)", for stack traces */
} RtFrame;

extern RtFrame *rt_top;
extern jref rt_exc; /* pending exception, or NULL */

static inline void rt_enter(RtFrame *f, jref *l, int nl, jref *s, int ns, const char *where)
{
	f->prev = rt_top;
	f->l = l;
	f->s = s;
	f->nl = (uint16_t)nl;
	f->ns = (uint16_t)ns;
	f->where = where;
	rt_top = f;
}

static inline void rt_leave(RtFrame *f)
{
	rt_top = f->prev;
}

/* Native helper: a frame with n reference slots r[0..n-1], all NULL. */
#define RT_NATIVE_FRAME(F, r, n, where) \
	jref r[n] = {0};                    \
	RtFrame F;                          \
	rt_enter(&F, r, n, NULL, 0, where)

/* ---------------------------------------------------------------- allocation and GC (rt_gc.c) */

jref rt_alloc(RtClass *cls, size_t size); /* zeroed; aborts when memory runs out */
jref rt_new(RtClass *cls);                /* instance of cls (class must be initialized) */
void rt_gc(void);                         /* full collection now */
void rt_root_add(jref *slot);             /* a global C variable that holds a reference */
void rt_root_range(jref *base, int count); /* count consecutive global references */
void rt_register_classes(RtClass *const *classes, int n); /* classes with static reference fields */

/* ---------------------------------------------------------------- classes and arrays (rt_class.c) */

int rt_instanceof(jref obj, RtClass *cls);         /* obj != NULL */
int rt_is_assignable(RtClass *from, RtClass *to);
RtClass *rt_array_of(RtClass *elem);               /* class of elem[] */
jref rt_new_array(RtClass *array_class, jint n);   /* throws NegativeArraySizeException */
jref rt_new_multi(RtClass *array_class, const jint *dims, int ndims);
int rt_init_class_slow(RtClass *cls);              /* returns 1 if an exception is pending */

static inline int rt_init_class(RtClass *cls)
{
	return cls->init_state == RT_INIT_DONE ? 0 : rt_init_class_slow(cls);
}

/* ---------------------------------------------------------------- dispatch (rt_class.c) */

/* Call site of invokevirtual / invokeinterface: monomorphic inline cache. */
typedef struct {
	const char *name, *desc;
	RtClass *cls;
	RtFn fn;
} RtSite;

RtFn rt_lookup_site(jref obj, RtSite *site);
RtFn rt_find_method(RtClass *cls, const char *name, const char *desc); /* NULL when absent */
/* Function of an invokespecial of a runtime class (super.m() from a game class that extends it): the method of cls
 * or of its superclasses, as JVM 6.5 invokespecial selects it; cached in site. Fatal error when absent. */
RtFn rt_special_fn(RtClass *cls, RtSite *site);

/* Function of the virtual method for receiver obj; NULL with a pending exception when obj is null. */
static inline RtFn rt_vfn(jref obj, RtSite *site)
{
	if (obj && obj->cls == site->cls)
		return site->fn;
	return rt_lookup_site(obj, site);
}

/* ---------------------------------------------------------------- exceptions (rt_exc.c) */

void rt_throw(jref exc);                           /* athrow: NULL becomes NullPointerException */
void rt_throw_new(RtClass *cls, const char *msg);  /* new exception with a message (may be NULL) */
void rt_throw_npe(void);
void rt_throw_aioobe(jint index, jint length);
void rt_throw_div0(void);
void rt_throw_cce(jref obj, RtClass *to);
void rt_throw_ase(jref value);
jref rt_catch(void);                               /* takes the pending exception */
void rt_report_uncaught(const char *context);      /* prints and clears the pending exception */
void rt_fatal(const char *fmt, ...);               /* linkage errors: message and exit */

/* Null check: 1 (with a pending NullPointerException) when obj is null. */
static inline int rt_nchk(jref obj)
{
	if (obj)
		return 0;
	rt_throw_npe();
	return 1;
}

/* Array check: null and bounds. */
static inline int rt_achk(jref arr, jint i)
{
	if (!arr) {
		rt_throw_npe();
		return 1;
	}
	if ((uint32_t)i >= (uint32_t)RT_ALEN(arr)) {
		rt_throw_aioobe(i, RT_ALEN(arr));
		return 1;
	}
	return 0;
}

/* aastore: checks plus the array store check. */
static inline int rt_aschk(jref arr, jint i, jref value)
{
	if (rt_achk(arr, i))
		return 1;
	RtClass *comp = arr->cls->component;
	if (value && comp != &java_lang_Object__class && !rt_instanceof(value, comp)) {
		rt_throw_ase(value);
		return 1;
	}
	return 0;
}

/* checkcast */
static inline int rt_cast(jref obj, RtClass *cls)
{
	if (!obj || rt_instanceof(obj, cls))
		return 0;
	rt_throw_cce(obj, cls);
	return 1;
}

#endif
