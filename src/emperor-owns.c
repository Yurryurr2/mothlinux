#include <dirent.h>
#include <stdio.h>
#include "common.h"

int main(int argc, char *argv[])
{
    const char *root = get_root();
    struct dirent **dir;
    char path[4096];
    char file[4096];
    int found = 0;

    if (argc != 2) {
        fprintf(stderr, "usage: emperor owns FILE\n");
        return 1;
    }
    snprintf(file, sizeof file, ".%s", argv[1]);

    snprintf(path, sizeof path, "%s" DB, root);
    int count = scandir(path, &dir, NULL, alphasort);

    for (int i = 0; i < count; i++) {
        char *name = dir[i]->d_name;

        snprintf(path, sizeof path, "%s" DB "/%s/manifest", root, name);
        if (has_line(path, file)) {
            printf("%s: %s\n", argv[1], name);
            found = 1;
        }
    }

    if (!found) {
        fprintf(stderr, "error: no package owns %s\n", argv[1]);
        return 1;
    }
    return 0;
}
