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

/* Classes of the JAR in packages of the platform. java.* and javax.* are protected: a CLDC device never loads a copy
 * of them from the JAR, so they are ignored. The vendor APIs are not: repackaged JARs carry Java copies of them (a
 * com.nokia.mid.ui.FullCanvas that extends a Motorola full screen canvas, Nokia Sound and DirectGraphics written on
 * MIDP) for phones without that API, and the game code relies on them (a cast of its canvas to the Motorola class).
 * On the phones the JAR was made for, the copy runs, so it is translated, under a C name of its own (mangle_jar_own)
 * that does not clash with the class of the engine. Source: CLDC 1.1 (JSR-139) 5.3.3 and MIDP 2.0 (JSR-118),
 * protected system packages; the cast is in the bytecode of a Tower Bloxx 1.2.4 adapted with JAM. Reliability:
 * certain. */
static const char *const VENDOR_PACKAGES[] = {
	"com/nokia/", "com/siemens/", "com/samsung/", "com/motorola/", "com/sonyericsson/", "com/mascotcapsule/",
	"com/vodafone/", "com/jblend/", "com/sprintpcs/",
};

static int starts_with(const char *s, const char *prefix) { return strncmp(s, prefix, strlen(prefix)) == 0; }

static int is_vendor_class(const char *name)
{
	for (size_t i = 0; i < sizeof(VENDOR_PACKAGES) / sizeof(VENDOR_PACKAGES[0]); i++)
		if (starts_with(name, VENDOR_PACKAGES[i]))
			return 1;
	return 0;
}

static int load_jar(Program *p, const char *path)
{
	int skipped = 0, own = 0;
	Zip z;
	if (zip_open(&z, path) != 0)
		return -1;
	p->classes = xcalloc((size_t)z.count, sizeof(ClassFile *));
	for (int i = 0; i < z.count; i++) {
		const char *name = z.entries[i].name;
		size_t len = strlen(name), size;
		if (len < 7 || strcmp(name + len - 6, ".class") != 0)
			continue;
		if (starts_with(name, "java/") || starts_with(name, "javax/")) {
			skipped++;
			continue;
		}
		uint8_t *data = zip_extract(&z, i, &size);
		ClassFile *c = xcalloc(1, sizeof(ClassFile));
		if (!data || class_parse(c, data, size, name) != 0) {
			fprintf(stderr, "j2c: cannot read %s from %s\n", name, path);
			zip_close(&z);
			return -1;
		}
		if (is_vendor_class(c->name))
			mangle_jar_own(c->name), own++;
		p->classes[p->nclasses++] = c;
	}
	zip_close(&z);
	if (skipped)
		fprintf(stderr, "j2c: %d classes of java/ and javax/ in the JAR ignored (protected packages)\n", skipped);
	if (own)
		fprintf(stderr, "j2c: %d classes of vendor API packages taken from the JAR (C names j2c_jar_...)\n", own);
	return 0;
}

/* 1 if class c names `name`: a Class entry of its constant pool, or a descriptor or signature with "L<name>;". */
static int refers_to(const ClassFile *c, const char *name)
{
	size_t n = strlen(name);
	for (int i = 1; i < c->cp_count; i++) {
		if (c->cp[i].tag == CP_CLASS && strcmp(cp_class_name(c, i), name) == 0)
			return 1;
		if (c->cp[i].tag != CP_UTF8)
			continue;
		for (const char *s = strchr(c->cp[i].utf8, 'L'); s; s = strchr(s + 1, 'L'))
			if (strncmp(s + 1, name, n) == 0 && s[n + 1] == ';')
				return 1;
	}
	return 0;
}

/* Keeps only the classes reachable from the roots: the entry class, or without one (--list-externals) every class
 * that extends MIDlet. A class that no kept class names never runs, as the CLDC has no reflection that could load it
 * (Class.forName is not provided by the engine): such classes are parts of a repackager's copy of a platform API that
 * the game does not use (an adapter for another phone). With no root found nothing is removed. */
static void keep_reachable(Program *p, const char *entry)
{
	char *keep = xcalloc((size_t)p->nclasses + 1, 1);
	int roots = 0, changed = 1, kept = 0;
	for (int i = 0; i < p->nclasses; i++) {
		const ClassFile *c = p->classes[i];
		if (entry ? strcmp(c->name, entry) == 0 : c->super && strcmp(c->super, "javax/microedition/midlet/MIDlet") == 0)
			keep[i] = 1, roots++;
	}
	while (roots && changed) {
		changed = 0;
		for (int i = 0; i < p->nclasses; i++)
			for (int k = 0; !keep[i] && k < p->nclasses; k++)
				if (keep[k] && refers_to(p->classes[k], p->classes[i]->name))
					keep[i] = 1, changed = 1;
	}
	for (int i = 0; i < p->nclasses; i++)
		if (!roots || keep[i])
			p->classes[kept++] = p->classes[i];
	if (kept < p->nclasses)
		fprintf(stderr, "j2c: %d classes of the JAR not used by the game ignored\n", p->nclasses - kept);
	p->nclasses = kept;
	free(keep);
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
	if (load_jar(&p, jar) != 0)
		return 1;
	keep_reachable(&p, list ? NULL : entry);
	if (translate_all(&p, list ? NULL : outdir) != 0)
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
