/*
 * rms_records.c - the record operations of javax.microedition.rms.RecordStore and the class descriptor.
 * Every change is written to the store's file before the call returns (rms_java_save); when that fails the
 * change is undone in memory where it can be (addRecord) and RecordStoreException is thrown.
 * Source: MIDP 2.0 (JSR-118), RecordStore. Reliability: certain.
 */
#include "rms_java.h"

#include <string.h>

#define M(n, d, f) {n, d, (RtFn)f}

/* data[off, off + n) must lie inside the array (a null array only with n == 0). */
static int check_range(jref data, jint off, jint n)
{
	if (!data) {
		if (n == 0 && off == 0)
			return 0;
		rt_throw_npe();
		return -1;
	}
	if (off < 0 || n < 0 || off > RT_ALEN(data) - n) {
		rt_throw_aioobe(off < 0 ? off : off + n, RT_ALEN(data));
		return -1;
	}
	return 0;
}

static const uint8_t *bytes_of(jref data, jint off) { return data ? RT_ADATA(data, uint8_t) + off : NULL; }

static jint rs_add_record(jref self, jref data, jint off, jint n)
{
	if (rms_java_closed(self) || check_range(data, off, n) != 0)
		return 0;
	RmsStore *s = RS(self)->st;
	int32_t id = rms_store_add(s, bytes_of(data, off), (uint32_t)n);
	if (id < 0) {
		rms_java_throw(id, 0);
		return 0;
	}
	if (rms_java_save(s) != 0) {
		rms_store_delete(s, id);
		return 0;
	}
	return id;
}

static void rs_set_record(jref self, jint id, jref data, jint off, jint n)
{
	if (rms_java_closed(self) || check_range(data, off, n) != 0)
		return;
	RmsStore *s = RS(self)->st;
	int rc = rms_store_set(s, id, bytes_of(data, off), (uint32_t)n);
	if (rc != 0)
		rms_java_throw(rc, id);
	else
		rms_java_save(s);
}

static void rs_delete_record(jref self, jint id)
{
	if (rms_java_closed(self))
		return;
	RmsStore *s = RS(self)->st;
	int rc = rms_store_delete(s, id);
	if (rc != 0)
		rms_java_throw(rc, id);
	else
		rms_java_save(s);
}

static RmsRecord *record_of(jref self, jint id)
{
	if (rms_java_closed(self))
		return NULL;
	RmsRecord *r = rms_store_find(RS(self)->st, id);
	if (!r)
		rms_java_throw(-3, id);
	return r;
}

static jref rs_get_record(jref self, jint id)
{
	RmsRecord *r = record_of(self, id);
	if (!r || r->len == 0)
		return NULL; /* MIDP 2.0: "if the record has no data, this method will return null" */
	jref arr = rt_new_array(rt_array_of(&rt_prim_B), (jint)r->len);
	if (arr)
		memcpy(RT_ADATA(arr, uint8_t), r->data, r->len);
	return arr;
}

static jint rs_get_record_into(jref self, jint id, jref buf, jint off)
{
	RmsRecord *r = record_of(self, id);
	if (!r || rt_nchk(buf))
		return 0;
	if (off < 0 || (jint)r->len > RT_ALEN(buf) - off) {
		rt_throw_aioobe(off < 0 ? off : off + (jint)r->len, RT_ALEN(buf));
		return 0;
	}
	if (r->len)
		memcpy(RT_ADATA(buf, uint8_t) + off, r->data, r->len);
	return (jint)r->len;
}

static jint rs_get_record_size(jref self, jint id)
{
	RmsRecord *r = record_of(self, id);
	return r ? (jint)r->len : 0;
}

static jint rs_num_records(jref self) { return rms_java_closed(self) ? 0 : (jint)RS(self)->st->count; }
static jint rs_next_id(jref self) { return rms_java_closed(self) ? 0 : RS(self)->st->next_id; }
static jint rs_version(jref self) { return rms_java_closed(self) ? 0 : (jint)RS(self)->st->version; }
static jlong rs_last_modified(jref self) { return rms_java_closed(self) ? 0 : RS(self)->st->modified_ms; }
static jint rs_size(jref self) { return rms_java_closed(self) ? 0 : (jint)RS(self)->st->bytes; }
static jint rs_size_available(jref self) { return rms_java_closed(self) ? 0 : (jint)(RMS_MAX_BYTES - RS(self)->st->bytes); }

static const RtMethod rs_methods[] = {
	M("closeRecordStore", "()V", rms_java_close), M("getName", "()Ljava/lang/String;", rms_java_get_name),
	M("addRecord", "([BII)I", rs_add_record), M("setRecord", "(I[BII)V", rs_set_record),
	M("deleteRecord", "(I)V", rs_delete_record), M("getRecord", "(I)[B", rs_get_record),
	M("getRecord", "(I[BI)I", rs_get_record_into), M("getRecordSize", "(I)I", rs_get_record_size),
	M("getNumRecords", "()I", rs_num_records), M("getNextRecordID", "()I", rs_next_id),
	M("getVersion", "()I", rs_version), M("getLastModified", "()J", rs_last_modified),
	M("getSize", "()I", rs_size), M("getSizeAvailable", "()I", rs_size_available),
};

RtClass javax_microedition_rms_RecordStore__class = {
	.name = "javax/microedition/rms/RecordStore", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_rms_RecordStore), .methods = rs_methods,
	.nmethods = sizeof(rs_methods) / sizeof(rs_methods[0]), .init_state = RT_INIT_DONE, .finalize = rms_java_finalize,
};
