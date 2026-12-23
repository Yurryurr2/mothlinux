#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include "common.h"

int main(int argc, char *argv[])
{
    struct dirent **dir;
    char path[4096];
    char version[256];
    int found = 0;

    if (argc != 2) {
        fprintf(stderr, "usage: emperor search WORD\n");
        return 1;
    }

    int count = scandir(REPO, &dir, NULL, alphasort);

    for (int i = 0; i < count; i++) {
        char *name = dir[i]->d_name;

        if (name[0] == '.' || strstr(name, argv[1]) == NULL)
            continue;
        snprintf(path, sizeof path, REPO "/%s/version", name);
        if (read_line(path, version, sizeof version)) {
            printf("%s %s\n", name, version);
            found = 1;
        }
    }

    if (!found) {
        fprintf(stderr, "error: nothing found for %s\n", argv[1]);
        return 1;
    }
    return 0;
}
