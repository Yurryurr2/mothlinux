#define _XOPEN_SOURCE 700
#include <ftw.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "common.h"

static const char *root;
static char db[2048];
static FILE *manifest;

/* copies to a temporary name first, so nobody ever sees half a file. */

int copy(char *from, char *to)
{
    char tmp[4200];
    char *cp[] = { "cp", "-a", from, tmp, NULL };

    snprintf(tmp, sizeof tmp, "%s.emperor-tmp", to);
    remove(tmp);
    if (run(cp) != 0 || rename(tmp, to) != 0) {
        fprintf(stderr, "error: cannot install %s\n", to);
        return 1;

    }
    return 0;
}

/* nftw calls this for every file and folder of the package */

int visit(const char *name, const struct stat *st, int type, struct FTW *ftw)
{
    char *path = (char *)name;
    char  to[4096];
    struct stat there;

    (void)ftw;
    snprintf(to, sizeof to, "%s%s", root, path + 1);

    if (type == FTW_D) {
        if (stat(to, &there) == 0)
            return 0;
        if (mkdir(to, 0755) != 0 || chmod(to, st->st_mode & 07777) != 0) {
            perror(to);
            return 1;
        }
        return 0;
    }

    fprintf(manifest, "%s\n", path);
    return copy(path, to);
}

int main(int argc, char *argv[])
{
    char path[4096], old[4096], new[4096];

    if (argc != 2) {
        fprintf(stderr, "usage: emperor install PKG\n");
        return 1;
    }
    char *pkg = argv[1];
    root = get_root();

    snprintf(path, sizeof path, REPO "/%s/version", pkg);
    if (access(path, F_OK) != 0) {
        fprintf(stderr, "error: no recipe for %s\n", pkg);
        return 1;
    }
    snprintf(new, sizeof new, PKGS "/%s", pkg);
    if (chdir(new) != 0) {
        fprintf(stderr, "error: %s is not built yet\n", pkg);
        return 1;
    }

    snprintf(db, sizeof db, "%s" DB "/%s", root, pkg);
    snprintf(old, sizeof old, "%s/manifest", db);
    snprintf(new, sizeof new, "%s/manifest.new", db);

    char *make_db[] = { "mkdir", "-p", db, NULL };
    char *save_version[] = { "cp", path, db, NULL };

    if (run(make_db) != 0 || (manifest = fopen(new, "w")) == NULL) {
        perror(db);
        return 1;
    }
    int failed = nftw(".", visit, 20, FTW_PHYS);

    if (fclose(manifest) != 0 || failed)
        return 1;
    if (rename(new, old) != 0 || run(save_version) != 0)
        return 1;
    printf("OK: %s installed\n", pkg);
    return 0;
}

