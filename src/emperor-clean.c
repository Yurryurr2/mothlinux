#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "common.h"

/* deletes files that only the old version of a package had */

int main(int argc, char *argv[])
{
    const char *root = get_root();
    char path[4096], new[4096], line[4096];

    if (argc != 2) {
        fprintf(stderr, "usage: emperor-clean PKG\n");
        return 1;
    }
    char *pkg = argv[1];

    snprintf(new, sizeof new, "%s" DB "/%s/manifest.new", root, pkg);
    snprintf(path, sizeof path, "%s" DB "/%s/manifest", root, pkg);
    FILE *f = fopen(path, "r");

    if (f == NULL || access(new, F_OK) != 0)
        return 0;

    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        if (strncmp(line, "./etc/", 6) == 0 || has_line(new, line))
            continue;
        if (used_elsewhere(root, pkg, line))
            continue;
        snprintf(path, sizeof path, "%s%s", root, line + 1);
        remove(path);
    }
    fclose(f);
    return 0;
}
