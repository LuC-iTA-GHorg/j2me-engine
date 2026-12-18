/*
 * ju_vector.c - java.util.Vector (CLDC 1.1 methods): an Object[] with a count, capacity doubling.
 * Source: CLDC 1.1 API. Reliability: certain.
 */
#include "jl.h"

#include <stdio.h>
#include <string.h>

struct java_util_Vector {
	struct java_lang_Object super;
	jref data; /* Object[] */
	jint count;
};

extern RtClass java_util_Vector__class;
#define V(o) ((struct java_util_Vector *)(o))
#define EL(o) RT_ADATA(V(o)->data, jref)

static int ensure(jref self, jint need)
{
	jint cap = RT_ALEN(V(self)->data);
	if (need <= cap)
		return 0;
	jref arr = rt_new_array(V(self)->data->cls, cap * 2 > need ? cap * 2 : need);
	if (!arr)
		return 1;
	memcpy(RT_ADATA(arr, jref), EL(self), (size_t)V(self)->count * sizeof(jref));
	V(self)->data = arr;
	return 0;
}

static int bad_index(jref self, jint i, jint limit)
{
	if (i >= 0 && i < limit)
		return 0;
	char msg[64];
	snprintf(msg, sizeof(msg), i < 0 ? "Array index out of range: %d" : "%d >= %d", i, V(self)->count);
	rt_throw_new(&java_lang_ArrayIndexOutOfBoundsException__class, msg);
	return 1;
}

void java_util_Vector__init__I(jref self, jint cap)
{
	V(self)->data = rt_new_array(rt_array_of(&java_lang_Object__class), cap);
}

void java_util_Vector__init__(jref self)
{
	java_util_Vector__init__I(self, 10);
}

jint java_util_Vector_size__(jref self) { return V(self)->count; }
jint java_util_Vector_isEmpty__(jref self) { return V(self)->count == 0; }

void java_util_Vector_addElement__Ljava_lang_Object_2(jref self, jref o)
{
	if (!ensure(self, V(self)->count + 1))
		EL(self)[V(self)->count++] = o;
}

jref java_util_Vector_elementAt__I(jref self, jint i)
{
	return bad_index(self, i, V(self)->count) ? NULL : EL(self)[i];
}

void java_util_Vector_setElementAt__Ljava_lang_Object_2I(jref self, jref o, jint i)
{
	if (!bad_index(self, i, V(self)->count))
		EL(self)[i] = o;
}

void java_util_Vector_removeElementAt__I(jref self, jint i)
{
	if (bad_index(self, i, V(self)->count))
		return;
	memmove(EL(self) + i, EL(self) + i + 1, (size_t)(V(self)->count - i - 1) * sizeof(jref));
	EL(self)[--V(self)->count] = NULL;
}

void java_util_Vector_insertElementAt__Ljava_lang_Object_2I(jref self, jref o, jint i)
{
	if (bad_index(self, i, V(self)->count + 1) || ensure(self, V(self)->count + 1))
		return;
	memmove(EL(self) + i + 1, EL(self) + i, (size_t)(V(self)->count - i) * sizeof(jref));
	EL(self)[i] = o;
	V(self)->count++;
}

jint java_util_Vector_indexOf__Ljava_lang_Object_2(jref self, jref o)
{
	for (jint i = 0; i < V(self)->count; i++) {
		jref e = EL(self)[i];
		if (o ? (e && rt_equals(o, e)) : !e)
			return i;
		if (rt_exc)
			return -1;
	}
	return -1;
}

jint java_util_Vector_contains__Ljava_lang_Object_2(jref self, jref o)
{
	return java_util_Vector_indexOf__Ljava_lang_Object_2(self, o) >= 0;
}

jint java_util_Vector_removeElement__Ljava_lang_Object_2(jref self, jref o)
{
	jint i = java_util_Vector_indexOf__Ljava_lang_Object_2(self, o);
	if (i >= 0)
		java_util_Vector_removeElementAt__I(self, i);
	return i >= 0;
}

void java_util_Vector_removeAllElements__(jref self)
{
	memset(EL(self), 0, (size_t)V(self)->count * sizeof(jref));
	V(self)->count = 0;
}

jref java_util_Vector_firstElement__(jref self) { return java_util_Vector_elementAt__I(self, 0); }
jref java_util_Vector_lastElement__(jref self) { return java_util_Vector_elementAt__I(self, V(self)->count - 1); }

void java_util_Vector_copyInto___3Ljava_lang_Object_2(jref self, jref arr)
{
	for (jint i = 0; i < V(self)->count; i++) {
		if (rt_aschk(arr, i, EL(self)[i]))
			return;
		RT_ADATA(arr, jref)[i] = EL(self)[i];
	}
}

#define M(n, d, f) {n, d, (RtFn)f}
static const RtMethod vector_methods[] = {
	M("size", "()I", java_util_Vector_size__),
	M("isEmpty", "()Z", java_util_Vector_isEmpty__),
	M("addElement", "(Ljava/lang/Object;)V", java_util_Vector_addElement__Ljava_lang_Object_2),
	M("elementAt", "(I)Ljava/lang/Object;", java_util_Vector_elementAt__I),
	M("setElementAt", "(Ljava/lang/Object;I)V", java_util_Vector_setElementAt__Ljava_lang_Object_2I),
	M("removeElementAt", "(I)V", java_util_Vector_removeElementAt__I),
	M("insertElementAt", "(Ljava/lang/Object;I)V", java_util_Vector_insertElementAt__Ljava_lang_Object_2I),
	M("indexOf", "(Ljava/lang/Object;)I", java_util_Vector_indexOf__Ljava_lang_Object_2),
	M("contains", "(Ljava/lang/Object;)Z", java_util_Vector_contains__Ljava_lang_Object_2),
	M("removeElement", "(Ljava/lang/Object;)Z", java_util_Vector_removeElement__Ljava_lang_Object_2),
	M("removeAllElements", "()V", java_util_Vector_removeAllElements__),
	M("firstElement", "()Ljava/lang/Object;", java_util_Vector_firstElement__),
	M("lastElement", "()Ljava/lang/Object;", java_util_Vector_lastElement__),
	M("copyInto", "([Ljava/lang/Object;)V", java_util_Vector_copyInto___3Ljava_lang_Object_2),
};
static const uint16_t vector_refs[] = {offsetof(struct java_util_Vector, data)};

RtClass java_util_Vector__class = {
	.name = "java/util/Vector", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct java_util_Vector), .refs = vector_refs, .nrefs = 1,
	.methods = vector_methods, .nmethods = sizeof(vector_methods) / sizeof(vector_methods[0]), .init_state = RT_INIT_DONE,
};
