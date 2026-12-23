#include <dirent.h>
#include <stdio.h>
#include "common.h"

int main(void)
{
    const char *root = get_root();
    struct dirent **dir;
    char path[4096];
    char version[256];

    snprintf(path,sizeof path, "%s" DB, root);
    int count = scandir(path, &dir, NULL, alphasort);

    for (int i = 0; i < count; i++) {
        char *name = dir[i]->d_name;

        if (name[0] == '.')
            continue;
        snprintf(path, sizeof path, "%s" DB "/%s/version", root, name);
        if (read_line(path, version, sizeof version))
            printf("%s %s\n", name, version);
    }
    return 0;
}
