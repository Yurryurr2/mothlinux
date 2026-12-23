#include <stdio.h>
#include "common.h"

int main (int argc, char *argv[])
{
    const char *root = get_root();
    char path[4096];
    char line[4096];

    if (argc < 2) {
        fprintf(stderr, "usage: emperor files PKG...\n");
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        snprintf(path, sizeof path, "%s" DB "/%s/manifest", root, argv[i]);
        FILE *f = fopen(path, "r");

        if (f == NULL) {
            fprintf(stderr, "error: %s is not installed\n", argv[i]);
            return 1;
        }
        while (fgets(line, sizeof line, f) != NULL)
            printf("%s", line + 1);
        fclose(f);
    }
    return 0;
}
