/*
 * rms_java.h - the Java side of the record stores: layout of RecordStore, its exception classes, and the
 * helpers shared by rms_java.c (opening, closing, deleting, listing) and rms_records.c (record access).
 * Reliability: certain.
 */
#ifndef J2ME_RMS_JAVA_H
#define J2ME_RMS_JAVA_H

#include "jl.h"
#include "rms.h"

struct javax_microedition_rms_RecordStore {
	struct java_lang_Object super;
	RmsStore *st;     /* shared by every RecordStore object that has the same store open */
	jint open;
};

extern RtClass javax_microedition_rms_RecordStore__class;
extern RtClass javax_microedition_rms_RecordStoreException__class, javax_microedition_rms_RecordStoreFullException__class;
extern RtClass javax_microedition_rms_RecordStoreNotFoundException__class, javax_microedition_rms_RecordStoreNotOpenException__class;
extern RtClass javax_microedition_rms_InvalidRecordIDException__class;

#define RS(o) ((struct javax_microedition_rms_RecordStore *)(o))

/* 1 (with RecordStoreNotOpenException pending) when the store is closed. */
int rms_java_closed(jref self);
/* Writes the store to its file; throws RecordStoreException and returns -1 on failure. */
int rms_java_save(RmsStore *s);
/* Throws the exception for a negative result of rms_store_add / set / delete. */
void rms_java_throw(int code, int32_t id);

void rms_java_close(jref self);
void rms_java_finalize(jref self);
jref rms_java_get_name(jref self);

#endif
