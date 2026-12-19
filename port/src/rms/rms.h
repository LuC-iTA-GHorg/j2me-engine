/*
 * rms.h - record stores of MIDP 2.0 (javax.microedition.rms) without any Java in it: the in-memory store
 * (rms_store.c), its file format (rms_file.c) and the operating system services (rms_os.c). rms_java.c
 * puts the Java class on top; rms_suite.c says where the files of the running MIDlet suite live.
 * Source: MIDP 2.0 (JSR-118), package javax.microedition.rms. Reliability: certain.
 */
#ifndef J2ME_RMS_H
#define J2ME_RMS_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define RMS_MAX_NAME 32                 /* characters of a record store name (MIDP 2.0) */
#define RMS_MAX_BYTES (4u << 20)        /* bytes of record data in one store; more is RecordStoreFullException */

typedef struct {
	int32_t id;          /* record ids start at 1 and are never reused */
	uint32_t len;
	uint8_t *data;       /* malloc'd, NULL when len is 0 */
} RmsRecord;

typedef struct RmsStore {
	char *name;          /* UTF-8 */
	uint32_t version;    /* +1 at every change */
	int32_t next_id;
	int64_t modified_ms; /* wall clock, milliseconds since 1970 */
	RmsRecord *recs;     /* sorted by id */
	size_t count, cap;
	uint32_t bytes;      /* sum of the record lengths */
	int opens;           /* how many RecordStore objects have it open */
	struct RmsStore *next;
} RmsStore;

/* ---------------------------------------------------------------- rms_store.c */

RmsStore *rms_store_new(const char *name);
void rms_store_free(RmsStore *s);
/* Returns the new id, or -1 when out of memory, -2 when the store would exceed RMS_MAX_BYTES. */
int32_t rms_store_add(RmsStore *s, const uint8_t *data, uint32_t len);
RmsRecord *rms_store_find(RmsStore *s, int32_t id); /* NULL when there is no such record */
/* 0, -1 out of memory, -2 full, -3 no such record. */
int rms_store_set(RmsStore *s, int32_t id, const uint8_t *data, uint32_t len);
int rms_store_delete(RmsStore *s, int32_t id);      /* 0, or -3 when there is no such record */

/* ---------------------------------------------------------------- rms_file.c */

/* Writes the store to path atomically (temporary file "<path>.<process id>.tmp", flushed to disk, then renamed over
 * path). 0 or -1. */
int rms_file_save(const RmsStore *s, const char *path);
/* Reads path into a new store. NULL with *status = 1 when the file does not exist, -1 when its content is damaged,
 * -2 when it exists but cannot be read now (locked, I/O error): such a file must not be set aside. */
RmsStore *rms_file_load(const char *path, int *status);
/* Removes the temporary files a crash left in dir (with a trailing slash); only safe while no other process saves
 * there, so after rms_os_lock. Returns how many there were, -1 if no dir. */
int rms_file_clean(const char *dir);

/* ---------------------------------------------------------------- rms_os.c */

/* Base folder of the per-user data of the engine: $J2ME_DATADIR, else "j2me-engine" in the Windows application
 * data folder (APPDATA), $XDG_DATA_HOME/j2me-engine or ~/.local/share/j2me-engine elsewhere. Returns 0 on success. */
int rms_os_data_dir(char *out, size_t n);
int rms_os_mkdirs(const char *path);                 /* the folder and its parents; 0 on success or if it exists */
FILE *rms_os_fopen(const char *path, const char *mode); /* "rb", "wb" or "r+b" */
int rms_os_missing(void);                            /* 1 when the last failed fopen or remove found no file */
int rms_os_sync(FILE *f);                            /* flushes to disk; 0 on success */
int rms_os_replace(const char *tmp, const char *dest); /* atomic rename, replacing dest; 0 on success */
int rms_os_remove(const char *path);                 /* 0 on success */
unsigned long rms_os_pid(void);                      /* id of this process */
int rms_os_exists(const char *path);
/* Calls cb(name, user) for every file of dir whose name ends with suffix; returns the count, -1 if no dir. */
int rms_os_list(const char *dir, const char *suffix, void (*cb)(const char *name, void *user), void *user);
int64_t rms_os_now_ms(void);
/* Locks the file path for this process until it ends; 0 if this process holds it, -1 if another one does (or no
 * file can be made). One lock per process: the first path that succeeds is kept. */
int rms_os_lock(const char *path);

/* ---------------------------------------------------------------- rms_suite.c */

/* The folder of the record stores of the running MIDlet suite, with a trailing slash (not created: see rms_os_mkdirs). */
const char *rms_suite_dir(void);
/* File name of a store inside rms_suite_dir: "rs_" + the name with unusual characters as %XX + ".rms". */
void rms_file_name(const char *store_name, char *out, size_t n);
/* The inverse: store name from a file name, 0 on success. */
int rms_store_name_from_file(const char *file, char *out, size_t n);
/* Creates the suite folder and locks it ("<suite folder>.lock") for this process, so that two running copies never
 * mix their saves; 0 when this process holds it, -1 (with one warning on stderr) when another running copy does.
 * The first time it succeeds it removes the temporary files a crashed run left (rms_file_clean). */
int rms_suite_lock(void);
/* Test hook: use dir (with a trailing '/') as the suite folder. */
void rms_suite_set_dir(const char *dir);

#endif
