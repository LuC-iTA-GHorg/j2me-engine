/*
 * rms_test.c - tests of the record store without Java: records and ids, limits, the file format (write, read,
 * reopen), damage detection, atomic replacement, file names, listing. Usage: rms_test <empty work folder>.
 */
#include "check.h"
#include "rms.h"

#include <stdlib.h>
#include <string.h>

static char dir[600];

static void path_of(const char *file, char *out, size_t n) { snprintf(out, n, "%s%s", dir, file); }

static void test_records(void)
{
	RmsStore *s = rms_store_new("settings");
	CHECK_EQ(rms_store_add(s, (const uint8_t *)"abc", 3), 1);
	CHECK_EQ(rms_store_add(s, (const uint8_t *)"", 0), 2);
	CHECK_EQ(rms_store_add(s, (const uint8_t *)"xyz!", 4), 3);
	CHECK_EQ(s->count, 3);
	CHECK_EQ(s->bytes, 7);
	CHECK(rms_store_find(s, 2) != NULL && rms_store_find(s, 2)->len == 0);
	CHECK(rms_store_find(s, 9) == NULL);
	CHECK_EQ(rms_store_delete(s, 2), 0);
	CHECK_EQ(rms_store_delete(s, 2), -3);
	CHECK_EQ(rms_store_add(s, (const uint8_t *)"n", 1), 4); /* ids are not reused */
	CHECK_EQ(rms_store_set(s, 1, (const uint8_t *)"ABCDE", 5), 0);
	CHECK(memcmp(rms_store_find(s, 1)->data, "ABCDE", 5) == 0);
	CHECK_EQ(rms_store_set(s, 77, (const uint8_t *)"x", 1), -3);
	CHECK_EQ(s->bytes, 5 + 4 + 1);
	uint32_t version = s->version;
	rms_store_add(s, (const uint8_t *)"v", 1);
	CHECK(s->version > version);
	rms_store_free(s);
}

static void test_limit(void)
{
	RmsStore *s = rms_store_new("big");
	uint8_t *block = calloc(1, RMS_MAX_BYTES);
	CHECK_EQ(rms_store_add(s, block, RMS_MAX_BYTES - 10), 1);
	CHECK_EQ(rms_store_add(s, block, 11), -2);
	CHECK_EQ(rms_store_add(s, block, 10), 2);
	CHECK_EQ(rms_store_set(s, 2, block, 11), -2);
	CHECK_EQ(s->bytes, RMS_MAX_BYTES);
	free(block);
	rms_store_free(s);
}

static void test_file_roundtrip(void)
{
	char path[700], tmp[720];
	path_of("rs_towermode.rms", path, sizeof path);
	snprintf(tmp, sizeof tmp, "%s.tmp", path);
	RmsStore *s = rms_store_new("towermode");
	uint8_t blob[300];
	for (int i = 0; i < 300; i++)
		blob[i] = (uint8_t)(i * 7);
	rms_store_add(s, blob, 300);
	rms_store_add(s, (const uint8_t *)"", 0);
	rms_store_add(s, (const uint8_t *)"last", 4);
	rms_store_delete(s, 2);
	CHECK_EQ(rms_file_save(s, path), 0);
	CHECK(!rms_os_exists(tmp)); /* the temporary file is gone: it was renamed over the real one */
	int status = 99;
	RmsStore *r = rms_file_load(path, &status);
	CHECK(r != NULL && status == 0);
	CHECK(strcmp(r->name, "towermode") == 0);
	CHECK_EQ(r->count, 2);
	CHECK_EQ(r->next_id, 4);
	CHECK_EQ(r->version, s->version);
	CHECK_EQ(r->modified_ms, s->modified_ms);
	CHECK(rms_store_find(r, 1) && rms_store_find(r, 1)->len == 300 && memcmp(rms_store_find(r, 1)->data, blob, 300) == 0);
	CHECK(rms_store_find(r, 3) && memcmp(rms_store_find(r, 3)->data, "last", 4) == 0);
	CHECK_EQ(rms_store_add(r, (const uint8_t *)"z", 1), 4); /* the next id survives the reload */
	rms_store_set(r, 1, (const uint8_t *)"short", 5);
	CHECK_EQ(rms_file_save(r, path), 0); /* saving over an existing file */
	RmsStore *again = rms_file_load(path, &status);
	CHECK(again && again->count == 3 && rms_store_find(again, 1)->len == 5);
	rms_store_free(again);
	rms_store_free(r);
	rms_store_free(s);
}

static void test_missing_and_damaged(void)
{
	char path[700];
	int status = 0;
	path_of("rs_nothing.rms", path, sizeof path);
	CHECK(rms_file_load(path, &status) == NULL);
	CHECK_EQ(status, 1);

	path_of("rs_damaged.rms", path, sizeof path);
	RmsStore *s = rms_store_new("damaged");
	rms_store_add(s, (const uint8_t *)"payload", 7);
	CHECK_EQ(rms_file_save(s, path), 0);
	FILE *f = rms_os_fopen(path, "r+b"); /* flip one byte of the data */
	fseek(f, 40, SEEK_SET);
	int c = fgetc(f);
	fseek(f, 40, SEEK_SET);
	fputc(c ^ 0x55, f);
	fclose(f);
	CHECK(rms_file_load(path, &status) == NULL);
	CHECK_EQ(status, -1);

	f = rms_os_fopen(path, "wb"); /* a file cut short */
	fwrite("J2RS", 1, 4, f);
	fclose(f);
	CHECK(rms_file_load(path, &status) == NULL);
	CHECK_EQ(status, -1);
	rms_store_free(s);
}

static void test_names(void)
{
	char file[300], back[300];
	rms_file_name("settings", file, sizeof file);
	CHECK(strcmp(file, "rs_settings.rms") == 0);
	rms_file_name("a b/c\\d.e", file, sizeof file);
	CHECK(strcmp(file, "rs_a%20b%2Fc%5Cd%2Ee.rms") == 0);
	CHECK_EQ(rms_store_name_from_file(file, back, sizeof back), 0);
	CHECK(strcmp(back, "a b/c\\d.e") == 0);
	rms_file_name("CON", file, sizeof file); /* a reserved Windows device name is safe behind the prefix */
	CHECK(strcmp(file, "rs_CON.rms") == 0);
	CHECK(rms_store_name_from_file("settings.rms", back, sizeof back) != 0);
	CHECK(rms_store_name_from_file("rs_bad%2.rms", back, sizeof back) != 0);
}

static void count_cb(const char *name, void *user)
{
	(void)name;
	(*(int *)user)++;
}

static void test_listing(void)
{
	int n = 0;
	CHECK(rms_os_list(dir, ".rms", count_cb, &n) >= 2); /* towermode and damaged */
	CHECK(n >= 2);
	n = 0;
	CHECK_EQ(rms_os_list("this-folder-does-not-exist/", ".rms", count_cb, &n), -1);
	char path[700];
	path_of("rs_towermode.rms", path, sizeof path);
	CHECK_EQ(rms_os_remove(path), 0);
	CHECK(!rms_os_exists(path));
	CHECK(rms_os_remove(path) != 0);
}

static void test_data_dir(void)
{
	char d[600];
	CHECK_EQ(rms_os_data_dir(d, sizeof d), 0);
	CHECK(strstr(d, "j2me-engine") != NULL || getenv("J2ME_DATADIR") != NULL);
}

int main(int argc, char **argv)
{
	if (argc < 2) {
		puts("usage: rms_test <work folder>");
		return 2;
	}
	snprintf(dir, sizeof dir, "%s/", argv[1]);
	CHECK_EQ(rms_os_mkdirs(dir), 0);
	test_records();
	test_limit();
	test_file_roundtrip();
	test_missing_and_damaged();
	test_names();
	test_listing();
	test_data_dir();
	return checks_report("rms_test");
}
