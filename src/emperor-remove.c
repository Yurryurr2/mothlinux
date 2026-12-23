#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "common.h"

int main(int argc, char *argv[])
{
    const char *root = get_root();
    char path[4096];
    char line[4096];

    if (argc != 2) {
        fprintf(stderr, "usage: emperor remove PKG\n");
        return 1;
    }
    char *pkg = argv[1];

    snprintf(path, sizeof path, "%s" DB "/%s/manifest", root, pkg);
    FILE *f = fopen(path, "r");

    if (f == NULL) {
        fprintf(stderr, "error: %s is not installed\n", pkg);
        return 1;
    }

    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        if (used_elsewhere(root, pkg, line))
            continue;
        snprintf(path, sizeof path, "%s%s", root, line + 1);
        if (remove(path) != 0 && errno != ENOENT) {
            perror(path);
            return 1;
        }
    }
    fclose(f);

    snprintf(path, sizeof path, "%s" DB "/%s", root, pkg);
    char *clean[] = { "rm", "-rf", path, NULL };

    if (run(clean) != 0)
        return 1;
    printf("OK: %s removed\n", pkg);
    return 0;
}

