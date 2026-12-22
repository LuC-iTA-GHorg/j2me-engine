/*
 * ju_hashtable.c - java.util.Hashtable (get, put, remove, containsKey, size, clear) with open addressing
 * (linear probing, tombstones on remove) over two Object[] arrays; keys use the virtual hashCode/equals.
 * java.util.Random: the 48-bit linear congruential generator of the Java API.
 * Source: CLDC 1.1 API; Random: Java SE API documentation of Random.next(int). Reliability: certain.
 * keys() enumerates a copy made at the call, in table order: not the order of Java's Hashtable, and changes made
 * while enumerating are not seen. elements() is not provided.
 */
#include "jl.h"
#include "rt_ops.h"

struct java_util_Hashtable {
	struct java_lang_Object super;
	jref keys, vals; /* Object[] */
	jint count, used; /* live entries; live + tombstones */
};

extern RtClass java_util_Hashtable__class, java_util_Random__class;
#define H(o) ((struct java_util_Hashtable *)(o))
#define K(o) RT_ADATA(H(o)->keys, jref)
#define VA(o) RT_ADATA(H(o)->vals, jref)

static struct java_lang_Object tombstone_obj = {{&java_lang_Object__class, NULL, 0, 0}};
#define TOMB ((jref)&tombstone_obj)

static int alloc_tables(jref self, jint cap)
{
	RtClass *oa = rt_array_of(&java_lang_Object__class);
	jref k = rt_new_array(oa, cap);
	if (!k)
		return 1;
	H(self)->keys = k; /* rooted through self before the second allocation */
	H(self)->vals = rt_new_array(oa, cap);
	H(self)->count = H(self)->used = 0;
	return H(self)->vals == NULL;
}

void java_util_Hashtable__init__I(jref self, jint cap)
{
	jint c = 16;
	while (c < cap * 2)
		c *= 2;
	alloc_tables(self, c);
}

void java_util_Hashtable__init__(jref self) { java_util_Hashtable__init__I(self, 8); }

/* Slot of key, or -1 when absent (rt_exc may be set by equals/hashCode). *free_slot gets an insertion slot. */
static jint find(jref self, jref key, jint *free_slot)
{
	uint32_t mask = (uint32_t)RT_ALEN(H(self)->keys) - 1, i = (uint32_t)rt_hash_code(key) & mask;
	*free_slot = -1;
	for (;; i = (i + 1) & mask) {
		jref k = K(self)[i];
		if (!k) {
			if (*free_slot < 0)
				*free_slot = (jint)i;
			return -1;
		}
		if (k == TOMB) {
			if (*free_slot < 0)
				*free_slot = (jint)i;
		} else if (k == key || rt_equals(key, k)) {
			return (jint)i;
		}
		if (rt_exc)
			return -1;
	}
}

jref java_util_Hashtable_get__Ljava_lang_Object_2(jref self, jref key)
{
	jint fs, i = rt_nchk(key) ? -1 : find(self, key, &fs);
	return i >= 0 ? VA(self)[i] : NULL;
}

jint java_util_Hashtable_containsKey__Ljava_lang_Object_2(jref self, jref key)
{
	jint fs;
	return !rt_nchk(key) && find(self, key, &fs) >= 0;
}

static int rehash(jref self)
{
	RT_NATIVE_FRAME(F, r, 2, "Hashtable.rehash");
	r[0] = H(self)->keys;
	r[1] = H(self)->vals;
	jint cap = RT_ALEN(r[0]), live = H(self)->count;
	int err = alloc_tables(self, live * 4 > cap ? cap * 2 : cap);
	for (jint i = 0; !err && i < cap; i++) {
		jref k = RT_ADATA(r[0], jref)[i];
		if (!k || k == TOMB)
			continue;
		jint fs;
		find(self, k, &fs);
		K(self)[fs] = k;
		VA(self)[fs] = RT_ADATA(r[1], jref)[i];
		H(self)->count++;
		H(self)->used++;
	}
	rt_leave(&F);
	return err;
}

jref java_util_Hashtable_put__Ljava_lang_Object_2Ljava_lang_Object_2(jref self, jref key, jref val)
{
	if (!key || !val) {
		rt_throw_npe();
		return NULL;
	}
	if ((H(self)->used + 1) * 2 > RT_ALEN(H(self)->keys) && rehash(self))
		return NULL;
	jint fs, i = find(self, key, &fs);
	if (rt_exc)
		return NULL;
	if (i >= 0) {
		jref old = VA(self)[i];
		VA(self)[i] = val;
		return old;
	}
	if (K(self)[fs] != TOMB)
		H(self)->used++;
	K(self)[fs] = key;
	VA(self)[fs] = val;
	H(self)->count++;
	return NULL;
}

jref java_util_Hashtable_remove__Ljava_lang_Object_2(jref self, jref key)
{
	jint fs, i = rt_nchk(key) ? -1 : find(self, key, &fs);
	if (i < 0)
		return NULL;
	jref old = VA(self)[i];
	K(self)[i] = TOMB;
	VA(self)[i] = NULL;
	H(self)->count--;
	return old;
}

jint java_util_Hashtable_size__(jref self) { return H(self)->count; }
jint java_util_Hashtable_isEmpty__(jref self) { return H(self)->count == 0; }
void java_util_Hashtable_clear__(jref self) { alloc_tables(self, RT_ALEN(H(self)->keys)); }

/* ---------------------------------------------------------------- keys() */

struct j2me_util_Keys {
	struct java_lang_Object super;
	jref items; /* Object[] with the keys */
	jint next;
};

extern RtClass j2me_util_Keys__class;
#define KE(o) ((struct j2me_util_Keys *)(o))
#define M(n, d, f) {n, d, (RtFn)f}

RtClass java_util_Enumeration__class = {.name = "java/util/Enumeration",
	.flags = RT_ACC_PUBLIC | RT_ACC_INTERFACE | RT_ACC_ABSTRACT, .size = sizeof(struct java_lang_Object), .init_state = RT_INIT_DONE};
RT_EXCEPTION_CLASS(java_util_NoSuchElementException, "java/util/NoSuchElementException", java_lang_RuntimeException)

static jint keys_has_more(jref self) { return KE(self)->next < RT_ALEN(KE(self)->items); }

static jref keys_next(jref self)
{
	if (keys_has_more(self))
		return RT_ADATA(KE(self)->items, jref)[KE(self)->next++];
	rt_throw_new(&java_util_NoSuchElementException__class, "Hashtable Enumerator");
	return NULL;
}

jref java_util_Hashtable_keys__(jref self)
{
	RT_NATIVE_FRAME(F, r, 3, "Hashtable.keys");
	r[0] = self;
	r[1] = rt_new_array(rt_array_of(&java_lang_Object__class), H(self)->count);
	if (r[1])
		r[2] = rt_new(&j2me_util_Keys__class);
	if (r[2]) {
		for (jint i = 0, n = 0; i < RT_ALEN(H(self)->keys); i++)
			if (K(self)[i] && K(self)[i] != TOMB)
				RT_ADATA(r[1], jref)[n++] = K(self)[i];
		KE(r[2])->items = r[1];
	}
	rt_leave(&F);
	return r[2];
}

static const RtMethod keys_methods[] = {
	M("hasMoreElements", "()Z", keys_has_more), M("nextElement", "()Ljava/lang/Object;", keys_next),
};
static const uint16_t keys_refs[] = {offsetof(struct j2me_util_Keys, items)};
static RtClass *const keys_ifaces[] = {&java_util_Enumeration__class};

RtClass j2me_util_Keys__class = {
	.name = "j2me/util/Keys", .super = &java_lang_Object__class, .interfaces = keys_ifaces, .ninterfaces = 1,
	.size = sizeof(struct j2me_util_Keys), .refs = keys_refs, .nrefs = 1,
	.methods = keys_methods, .nmethods = sizeof(keys_methods) / sizeof(keys_methods[0]), .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Hashtable */

static const RtMethod hashtable_methods[] = {
	M("keys", "()Ljava/util/Enumeration;", java_util_Hashtable_keys__),
	M("get", "(Ljava/lang/Object;)Ljava/lang/Object;", java_util_Hashtable_get__Ljava_lang_Object_2),
	M("put", "(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;", java_util_Hashtable_put__Ljava_lang_Object_2Ljava_lang_Object_2),
	M("remove", "(Ljava/lang/Object;)Ljava/lang/Object;", java_util_Hashtable_remove__Ljava_lang_Object_2),
	M("containsKey", "(Ljava/lang/Object;)Z", java_util_Hashtable_containsKey__Ljava_lang_Object_2),
	M("size", "()I", java_util_Hashtable_size__),
	M("isEmpty", "()Z", java_util_Hashtable_isEmpty__),
	M("clear", "()V", java_util_Hashtable_clear__),
};
static const uint16_t hashtable_refs[] = {offsetof(struct java_util_Hashtable, keys), offsetof(struct java_util_Hashtable, vals)};

RtClass java_util_Hashtable__class = {
	.name = "java/util/Hashtable", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_util_Hashtable), .refs = hashtable_refs, .nrefs = 2,
	.methods = hashtable_methods, .nmethods = sizeof(hashtable_methods) / sizeof(hashtable_methods[0]), .init_state = RT_INIT_DONE,
};

/* ---------------------------------------------------------------- Random */

struct java_util_Random {
	struct java_lang_Object super;
	jlong seed;
};

#define R(o) ((struct java_util_Random *)(o))
#define MULT INT64_C(0x5DEECE66D)
#define MASK ((INT64_C(1) << 48) - 1)

void java_util_Random_setSeed__J(jref self, jlong seed) { R(self)->seed = (seed ^ MULT) & MASK; }
void java_util_Random__init__J(jref self, jlong seed) { java_util_Random_setSeed__J(self, seed); }
void java_util_Random__init__(jref self) { java_util_Random_setSeed__J(self, rt_time_millis()); }

static jint next_bits(jref self, int bits)
{
	R(self)->seed = rt_ladd(rt_lmul(R(self)->seed, MULT), 0xB) & MASK;
	return rt_l2i(rt_lushr(R(self)->seed, 48 - bits));
}

jint java_util_Random_nextInt__(jref self) { return next_bits(self, 32); }

jint java_util_Random_nextInt__I(jref self, jint n)
{
	if (n <= 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "bound must be positive");
		return 0;
	}
	if ((n & -n) == n)
		return (jint)(((jlong)n * (jlong)next_bits(self, 31)) >> 31);
	jint bits, val;
	do {
		bits = next_bits(self, 31);
		val = bits % n;
	} while (rt_iadd(rt_isub(bits, val), n - 1) < 0); /* wraps around, as in Java */
	return val;
}

jlong java_util_Random_nextLong__(jref self)
{
	jlong hi = next_bits(self, 32);
	return rt_ladd(rt_lshl(hi, 32), next_bits(self, 32));
}

static const RtMethod random_methods[] = {
	M("nextInt", "()I", java_util_Random_nextInt__),
	M("nextInt", "(I)I", java_util_Random_nextInt__I),
	M("nextLong", "()J", java_util_Random_nextLong__),
	M("setSeed", "(J)V", java_util_Random_setSeed__J),
};

RtClass java_util_Random__class = {
	.name = "java/util/Random", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC, .size = sizeof(struct java_util_Random),
	.methods = random_methods, .nmethods = sizeof(random_methods) / sizeof(random_methods[0]), .init_state = RT_INIT_DONE,
};
