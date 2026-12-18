/*
 * j2c - translates the classes of a JAR (Java bytecode, CLDC/MIDP) into C for the runtime in port/src.
 *
 *   j2c <file.jar> --out <dir> --midlet <Class>   one C file per class, j2c_game.h, j2c_entry.c (MIDlet entry)
 *   j2c <file.jar> --out <dir> --main <Class>     same, entry is the static main(String[]) of Class (tests)
 *   j2c <file.jar> --list-externals                system classes, methods and fields the classes use
 *
 * The generated files come from the user's own JAR and are never committed. Design: docs/ENGINE.md.
 */
#include "emit.h"
#include "../../src/jar/zip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int emit_class_file(Program *p, const ClassFile *c, Buf *out);
void emit_header(Program *p, Buf *out);
int emit_entry(Program *p, const char *main_class, int is_midlet, Buf *out);

static int load_jar(Program *p, const char *path)
{
	Zip z;
	if (zip_open(&z, path) != 0)
		return -1;
	p->classes = xcalloc((size_t)z.count, sizeof(ClassFile *));
	for (int i = 0; i < z.count; i++) {
		const char *name = z.entries[i].name;
		size_t len = strlen(name), size;
		if (len < 7 || strcmp(name + len - 6, ".class") != 0)
			continue;
		uint8_t *data = zip_extract(&z, i, &size);
		ClassFile *c = xcalloc(1, sizeof(ClassFile));
		if (!data || class_parse(c, data, size, name) != 0) {
			fprintf(stderr, "j2c: cannot read %s from %s\n", name, path);
			zip_close(&z);
			return -1;
		}
		p->classes[p->nclasses++] = c;
	}
	zip_close(&z);
	return 0;
}

static int write_file(const char *dir, const char *name, const Buf *b)
{
	char *path = fmt("%s/%s", dir, name);
	FILE *f = fopen(path, "wb");
	int ok = f && fwrite(b->s, 1, b->len, f) == b->len;
	if (f)
		ok = (fclose(f) == 0) && ok;
	if (!ok)
		fprintf(stderr, "j2c: cannot write %s\n", path);
	free(path);
	return ok ? 0 : -1;
}

static int translate_all(Program *p, const char *outdir)
{
	for (int i = 0; i < p->nclasses; i++) {
		Buf b = {0};
		if (emit_class_file(p, p->classes[i], &b) != 0) {
			buf_free(&b);
			return -1;
		}
		if (outdir) {
			char *m = mangle(p->classes[i]->name), *name = fmt("%s.c", m);
			int rc = write_file(outdir, name, &b);
			free(m);
			free(name);
			if (rc != 0) {
				buf_free(&b);
				return -1;
			}
		}
		buf_free(&b);
	}
	return 0;
}

static const char *const ext_kind_name[] = {"class", "static", "special", "virtual", "getstatic", "getfield"};

static void list_externals(Program *p)
{
	prog_sort_ext(p);
	for (int i = 0; i < p->next; i++) {
		const ExtRef *x = &p->ext[i];
		if (x->kind == EXT_CLASS)
			printf("class    %s\n", x->cls);
		else
			printf("%-8s %s.%s%s%s\n", ext_kind_name[x->kind], x->cls, x->name, x->kind >= EXT_STATIC_FIELD ? " " : "", x->desc);
	}
}

static int usage(void)
{
	fputs("usage: j2c <file.jar> --out <dir> (--midlet <Class> | --main <Class>)\n"
	      "       j2c <file.jar> --list-externals\n", stderr);
	return 1;
}

int main(int argc, char **argv)
{
	const char *jar = NULL, *outdir = NULL, *entry = NULL;
	int is_midlet = 0, list = 0;
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--out") == 0 && i + 1 < argc)
			outdir = argv[++i];
		else if ((strcmp(argv[i], "--midlet") == 0 || strcmp(argv[i], "--main") == 0) && i + 1 < argc) {
			is_midlet = argv[i][2] == 'm' && argv[i][3] == 'i';
			entry = argv[++i];
		} else if (strcmp(argv[i], "--list-externals") == 0)
			list = 1;
		else if (argv[i][0] != '-' && !jar)
			jar = argv[i];
		else
			return usage();
	}
	if (!jar || (!list && (!outdir || !entry)))
		return usage();
	Program p;
	memset(&p, 0, sizeof(p));
	if (load_jar(&p, jar) != 0 || translate_all(&p, list ? NULL : outdir) != 0)
		return 1;
	if (list) {
		list_externals(&p);
		return 0;
	}
	Buf h = {0}, en = {0};
	if (emit_entry(&p, entry, is_midlet, &en) != 0)
		return 1;
	emit_header(&p, &h);
	if (write_file(outdir, "j2c_game.h", &h) != 0 || write_file(outdir, "j2c_entry.c", &en) != 0)
		return 1;
	fprintf(stderr, "j2c: %d classes, %d string literals, %d external references\n", p.nclasses, p.nlits, p.next);
	return 0;
}
