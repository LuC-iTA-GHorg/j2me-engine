/*
 * rms_names.c - how a record store name becomes a file name and back: "rs_" + the name with every byte that is
 * not a letter, digit, '-' or '_' written as %XX + ".rms". The prefix keeps names such as CON (reserved by
 * Windows) harmless, and the encoding makes any store name a valid file name. Reliability: certain (own format).
 */
#include "rms.h"

#include <string.h>

void rms_file_name(const char *store_name, char *out, size_t n)
{
	static const char hex[] = "0123456789ABCDEF";
	size_t o = 0;
	const char *prefix = "rs_";
	for (; *prefix && o + 1 < n; prefix++)
		out[o++] = *prefix;
	for (const unsigned char *p = (const unsigned char *)store_name; *p && o + 4 < n; p++) {
		if ((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || *p == '-' || *p == '_') {
			out[o++] = (char)*p;
		} else {
			out[o++] = '%';
			out[o++] = hex[*p >> 4];
			out[o++] = hex[*p & 15];
		}
	}
	snprintf(out + o, n - o, ".rms");
}

static int hexval(char c)
{
	return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

int rms_store_name_from_file(const char *file, char *out, size_t n)
{
	size_t len = strlen(file), o = 0;
	if (len < 8 || strncmp(file, "rs_", 3) != 0 || strcmp(file + len - 4, ".rms") != 0)
		return -1;
	for (size_t i = 3; i < len - 4; i++) {
		int c = (unsigned char)file[i];
		if (c == '%') {
			if (i + 2 >= len - 4 || hexval(file[i + 1]) < 0 || hexval(file[i + 2]) < 0)
				return -1;
			c = hexval(file[i + 1]) << 4 | hexval(file[i + 2]);
			i += 2;
		}
		if (o + 1 >= n)
			return -1;
		out[o++] = (char)c;
	}
	out[o] = 0;
	return 0;
}
