#include <stdio.h>
#include "common.h"

int main(int argc, char *argv[])
{
    const char *root = get_root();
    char path[4096];
    char line[4096];

    if (argc < 2) {
        fprintf(stderr, "usage: emperor info PKG...\n");
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        char *pkg = argv [i];

        snprintf(path, sizeof path, REPO "/%s/version", pkg);
        if (!read_line(path, line, sizeof line)) {
            fprintf(stderr, "error: no recipe for %s\n", pkg);
            return 1;
        }
        printf("name:      %s\n", pkg);
        printf("version:   %s\n", line);

        snprintf(path, sizeof path, REPO "/%s/sources", pkg);
        if (read_line(path, line, sizeof line))
            printf("source:    %s\n", line);

        snprintf(path, sizeof path, "%s" DB "/%s/version", root, pkg);
        if (!read_line(path, line, sizeof line)) {
            printf("installed: no\n");
            continue;
        }
        snprintf(path, sizeof path, "%s" DB "/%s/manifest", root, pkg);
        printf("installed: %s, %d files\n", line, count_lines(path));
    }
    return 0;
}
