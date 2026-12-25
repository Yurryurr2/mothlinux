#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "common.h"
#define VERSION "0.0.2"

/* fetches, checks, builds and installs one package. */

int install(char *pkg)
{
    char path[4096], url[2048], sum[256];

    snprintf(path, sizeof path, REPO "/%s/sources", pkg);
    if (read_line(path, url, sizeof url)) {
        char *slash = strrchr(url, '/');
        char *file = slash ? slash + 1 : url;
        char *fetch[] = { "emperor-fetch", url, NULL };
        char *verify[] = { "emperor-verify", file, sum, NULL };

        snprintf(path, sizeof path, REPO "/%s/checksums", pkg);
        if (!read_line(path, sum, sizeof sum)) {
            fprintf(stderr, "error: no checksums for %s\n", pkg);
            return 1;
        }
        snprintf(path, sizeof path, SOURCES "/%s", file);
        if (access(path, F_OK) != 0 && run(fetch) != 0)
            return 1;
        if (run(verify) != 0)
            return 1;
    }

    char *build[] = { "emperor-build", pkg, NULL };
    char *copy[] = { "emperor-install", pkg, NULL };

    return run(build) != 0 || run(copy) != 0;
}

int main(int argc, char *argv[])
{
    char *simple[] = { "list", "outdated", "search", "info", "files", "owns", "upgrade" };
    char path[4096];

    if (argc > 2 && strcmp(argv[1], "install") == 0) {
        for (int i = 2; i < argc; i++) {
            snprintf(path, sizeof path, REPO "/%s/version", argv[i]);
            if (access(path, F_OK) != 0) {
                fprintf(stderr, "error: no recipe for %s\n", argv[i]);
                return 1;
            }
        }
        for (int i = 2; i < argc; i++)
            if (install(argv[i]) != 0)
                return 1;
        return 0;
    }

    if (argc > 2 && strcmp(argv[1], "remove") == 0) {
        for (int i = 2; i < argc; i++) {
            char *delete[] = { "emperor-remove", argv[i], NULL };

            if (run(delete) != 0)
                return 1;
        }
        return 0;
    }

    if (argc == 2 && strcmp(argv[1], "version") == 0) {
        puts("emperor " VERSION);
        return 0;
    }

    for (int i = 0; argc > 1 && i < 7; i++) {
        if (strcmp(argv[1], simple[i]) == 0) {
            snprintf(path, sizeof path, "emperor-%s", argv[1]);
            argv[1] = path;
            return run(argv + 1);
        }
    }

    fprintf(stderr, "usage: emperor install|remove|info|files|search|owns NAME...\n");
    fprintf(stderr, "       emperor list|outdated|upgrade|version\n");
    return 1;
}
