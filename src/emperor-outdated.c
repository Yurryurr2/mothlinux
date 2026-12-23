#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include "common.h"

int main(void)
{
    const char *root = get_root();
    struct dirent **dir;
    char path[4096];
    char old[256];
    char new[256];

    snprintf(path,sizeof path, "%s" DB, root);
    int count = scandir(path, &dir, NULL, alphasort);

    for (int i = 0; i < count; i++) {
        char *name = dir[i]->d_name;

        if (name[0] == '.')
            continue;
        snprintf(path, sizeof path, "%s" DB "/%s/version", root, name);
        if (!read_line(path, old, sizeof old))
            continue;
        snprintf(path, sizeof path, REPO "/%s/version", name);
        if (!read_line(path, new, sizeof new))
            continue;
        if (strcmp(old, new) != 0)
            printf("%s %s -> %s\n", name, old, new);
    }
    return 0;
}
