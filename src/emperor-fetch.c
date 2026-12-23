#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "common.h"

#define TMP BUILD "/.git-fetch"

/* git+URL#COMMIT: clones the repo and packs that commit */
int fetch_git(char *url, char *file)
{
    char out[4096];
    char *commit = strchr(url, '#');

    if (commit == NULL) {
        fprintf(stderr, "error: no #COMMIT in %s\n", url);
        return 1;
    }
    snprintf(out, sizeof out, SOURCES "/%s", file);
    *commit = '\0';
    commit++;

    char *clean[] = { "rm", "-rf", TMP, NULL};
    char *clone[] = { "git", "clone", "-q", url, TMP, NULL };
    char *pack[] = { "git", "-C", TMP, "archive", "--format=tar", "--prefix=src/", "-o", out, commit, NULL };

    run(clean);
    if (run(clone) != 0) {
        fprintf(stderr, "error: download failed\n");
        return 1;
    }
    if (run(pack) != 0) {
        fprintf(stderr, "error: commit not found\n");
        remove(out);
        return 1;
    }
    return run(clean);
    }

    int main(int argc, char *argv[])
    {
        char file[4096];

    if (argc != 2) {
        fprintf(stderr, "usage: emperor fetch URL\n");
        return 1;
    }
    char *url = argv[1];
    char *slash = strrchr(url, '/');

    if (slash == NULL) {
        fprintf(stderr, "error: %s is not a URL\n", url);
        return 1;
    }
    snprintf(file, sizeof file, "%s", slash + 1);

    mkdir(SOURCES, 0755);
    if (chdir(SOURCES) != 0) {
        perror(SOURCES);
        return 1;
    }

    if (strncmp(url, "git+", 4) == 0) {
        if (fetch_git(url + 4, file) != 0)
            return 1;
    } else {
        char *curl[] = { "curl", "-fLO", url, NULL };

        if (run(curl) != 0) {
            fprintf(stderr, "error: download failed \n");
            return 1;
        }
    }
    printf("OK: %s\n", file);
    return 0;
}
