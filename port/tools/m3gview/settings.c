/*
 * settings.c - reads settings/<name>.txt: the paths of the user's own files are never written in the code.
 */
#include "settings.h"

#include <stdio.h>
#include <string.h>

int settings_read(const char *dir, const char *name, char *out, size_t outsz)
{
    char path[512], line[1024];
    FILE *f;
    snprintf(path, sizeof path, "%s/%s.txt", dir, name);
    f = fopen(path, "r");
    if (!f) {
        return -1;
    }
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r' || line[n - 1] == ' ')) {
            line[--n] = 0;
        }
        if (n > 0 && line[0] != '#') {
            snprintf(out, outsz, "%s", line);
            fclose(f);
            return 0;
        }
    }
    fclose(f);
    return -1;
}
