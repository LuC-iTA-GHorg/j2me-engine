/*
 * rms_java.c - javax.microedition.rms.RecordStore: opening, closing, deleting and listing record stores,
 * and the RecordStore exception classes. A store is read from its file when first opened and written back,
 * atomically, after every change (rms_file.c), so a record is on disk when addRecord returns. Several
 * RecordStore objects for the same name share one RmsStore. A file whose content is damaged is set aside as
 * "<file>.bad" and the store starts empty; one that cannot be read now (locked) throws RecordStoreException and
 * stays as it is. The suite folder is locked for the process (rms_suite_lock): a second running copy of the
 * program on the same folder gets RecordStoreException instead of mixing its saves with the first one.
 * RecordEnumeration and the listeners are not provided (the games do not use them).
 * Source: MIDP 2.0 (JSR-118). Reliability: certain.
 */
#include "rms_java.h"

#include <stdlib.h>
#include <string.h>

RT_EXCEPTION_CLASS(javax_microedition_rms_RecordStoreException, "javax/microedition/rms/RecordStoreException", java_lang_Exception)
RT_EXCEPTION_CLASS(javax_microedition_rms_RecordStoreFullException, "javax/microedition/rms/RecordStoreFullException",
	javax_microedition_rms_RecordStoreException)
RT_EXCEPTION_CLASS(javax_microedition_rms_RecordStoreNotFoundException, "javax/microedition/rms/RecordStoreNotFoundException",
	javax_microedition_rms_RecordStoreException)
RT_EXCEPTION_CLASS(javax_microedition_rms_RecordStoreNotOpenException, "javax/microedition/rms/RecordStoreNotOpenException",
	javax_microedition_rms_RecordStoreException)
RT_EXCEPTION_CLASS(javax_microedition_rms_InvalidRecordIDException, "javax/microedition/rms/InvalidRecordIDException",
	javax_microedition_rms_RecordStoreException)

static RmsStore *open_stores; /* stores with at least one open RecordStore object */

/* 0 when this process owns the suite folder; else RecordStoreException pending and -1. */
static int owned(void)
{
	if (rms_suite_lock() == 0)
		return 0;
	rt_throw_new(&javax_microedition_rms_RecordStoreException__class, "the record stores are in use by another running copy");
	return -1;
}

static void file_path(const char *store_name, char *out, size_t n)
{
	char file[400];
	rms_file_name(store_name, file, sizeof file);
	snprintf(out, n, "%s%s", rms_suite_dir(), file);
}

int rms_java_closed(jref self)
{
	if (RS(self)->open)
		return 0;
	rt_throw_new(&javax_microedition_rms_RecordStoreNotOpenException__class, "the record store is closed");
	return 1;
}

int rms_java_save(RmsStore *s)
{
	char path[1500];
	if (owned() != 0)
		return -1;
	file_path(s->name, path, sizeof path);
	if (rms_file_save(s, path) == 0)
		return 0;
	rt_throw_new(&javax_microedition_rms_RecordStoreException__class, "cannot write the record store");
	return -1;
}

void rms_java_throw(int code, int32_t id)
{
	char msg[48];
	switch (code) {
	case -2: rt_throw_new(&javax_microedition_rms_RecordStoreFullException__class, "the record store is full"); break;
	case -3:
		snprintf(msg, sizeof msg, "no record %d", (int)id);
		rt_throw_new(&javax_microedition_rms_InvalidRecordIDException__class, msg);
		break;
	default: rt_throw_new(&java_lang_OutOfMemoryError__class, "record store"); break;
	}
}

static RmsStore *find_open(const char *name)
{
	for (RmsStore *s = open_stores; s; s = s->next)
		if (strcmp(s->name, name) == 0)
			return s;
	return NULL;
}

/* The store from its file (or a new one when create is set); NULL with an exception pending. */
static RmsStore *load_or_create(const char *name, int create)
{
	char path[1500];
	int status = 0;
	if (owned() != 0)
		return NULL;
	file_path(name, path, sizeof path);
	RmsStore *s = rms_file_load(path, &status);
	if (s)
		return s;
	if (status == -2) { /* there, but locked or unreadable now: never set aside or replaced */
		rt_throw_new(&javax_microedition_rms_RecordStoreException__class, "cannot read the record store");
		return NULL;
	}
	if (status < 0) { /* damaged content: keep the file for the user, start again */
		char bad[1520];
		snprintf(bad, sizeof bad, "%s.bad", path);
		rms_os_replace(path, bad);
		status = 1;
	}
	if (!create) {
		rt_throw_new(&javax_microedition_rms_RecordStoreNotFoundException__class, name);
		return NULL;
	}
	s = rms_store_new(name);
	if (!s || rms_java_save(s) != 0) {
		if (!s)
			rt_throw_new(&java_lang_OutOfMemoryError__class, "record store");
		rms_store_free(s);
		return NULL;
	}
	return s;
}

jref javax_microedition_rms_RecordStore_openRecordStore__Ljava_lang_String_2Z(jref name, jint create)
{
	if (rt_nchk(name))
		return NULL;
	if (RT_STR_LEN(name) < 1 || RT_STR_LEN(name) > RMS_MAX_NAME) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "bad record store name");
		return NULL;
	}
	char *utf8 = rt_string_to_utf8(name);
	RmsStore *s = find_open(utf8);
	if (!s) {
		s = load_or_create(utf8, create);
		if (s) {
			s->next = open_stores;
			open_stores = s;
		}
	}
	free(utf8);
	if (!s)
		return NULL;
	s->opens++;
	jref rs = rt_new(&javax_microedition_rms_RecordStore__class);
	RS(rs)->st = s;
	RS(rs)->open = 1;
	return rs;
}

static void release(struct javax_microedition_rms_RecordStore *rs)
{
	RmsStore *s = rs->st;
	rs->open = 0;
	if (--s->opens > 0)
		return;
	for (RmsStore **pp = &open_stores; *pp; pp = &(*pp)->next)
		if (*pp == s) {
			*pp = s->next;
			break;
		}
	rms_store_free(s);
}

void rms_java_close(jref self)
{
	if (!rms_java_closed(self))
		release(RS(self));
}

void rms_java_finalize(jref self)
{
	if (RS(self)->open)
		release(RS(self));
}

void javax_microedition_rms_RecordStore_deleteRecordStore__Ljava_lang_String_2(jref name)
{
	if (rt_nchk(name))
		return;
	char *utf8 = rt_string_to_utf8(name);
	char path[1500];
	file_path(utf8, path, sizeof path);
	if (find_open(utf8))
		rt_throw_new(&javax_microedition_rms_RecordStoreException__class, "the record store is open");
	else if (owned() != 0)
		; /* exception pending */
	else if (rms_os_remove(path) != 0) {
		if (rms_os_missing())
			rt_throw_new(&javax_microedition_rms_RecordStoreNotFoundException__class, utf8);
		else /* there but locked: the file stays, and so does the store */
			rt_throw_new(&javax_microedition_rms_RecordStoreException__class, "cannot delete the record store");
	}
	free(utf8);
}

typedef struct {
	char names[64][RMS_MAX_NAME * 4 + 1];
	int n;
} Names;

static void collect(const char *file, void *user)
{
	Names *l = user;
	if (l->n < 64 && rms_store_name_from_file(file, l->names[l->n], sizeof l->names[0]) == 0)
		l->n++;
}

jref javax_microedition_rms_RecordStore_listRecordStores__(void)
{
	RT_NATIVE_FRAME(F, r, 2, "RecordStore.listRecordStores");
	static Names list;
	list.n = 0;
	if (rms_suite_lock() == 0) /* another running copy: no stores (listRecordStores throws nothing) */
		rms_os_list(rms_suite_dir(), ".rms", collect, &list);
	if (list.n > 0) {
		r[0] = rt_new_array(rt_array_of(&java_lang_String__class), list.n);
		for (int i = 0; i < list.n; i++) {
			r[1] = rt_string_from_utf8(list.names[i]);
			RT_ADATA(r[0], jref)[i] = r[1];
		}
	}
	rt_leave(&F);
	return r[0];
}

jref rms_java_get_name(jref self) { return rms_java_closed(self) ? NULL : rt_string_from_utf8(RS(self)->st->name); }
