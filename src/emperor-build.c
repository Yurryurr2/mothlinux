#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "common.h"

/* unpacks a source file and moves its folder to build */

int unpack(char *file, char *tmp, char *build)
{
    char path[4096] = "";
    char *mode = "-xf";
    struct dirent *d;
    int count = 0;

    if (strstr(file, ".gz") != NULL)
        mode = "-xzf";
    else if (strstr(file, ".xz") != NULL)
        mode = "-xJf";
    else if (strstr(file, ".bz2") != NULL)
        mode = "-xjf";

    char *tar[] = { "tar", mode, file, "-C", tmp, NULL };

    mkdir(tmp, 0755);
    if (run(tar) != 0) {
        fprintf(stderr, "error: cannot unpack %s\n", file);
        return 1;
    }

    DIR *dir = opendir(tmp);

    if (dir == NULL)
        return 1;
    while ((d = readdir(dir)) != NULL) {
        if (d->d_name[0] == '.')
            continue;
        snprintf(path, sizeof path, "%s/%s", tmp, d->d_name);
        count++;
    }
    closedir(dir);

    if (count != 1 || rename(path, build) != 0) {
        fprintf(stderr, "error: %s needs exactly one folder inside\n", file);
        return 1;
    }
    return rmdir(tmp);
}

int main(int argc, char *argv[])
{
    char version[256], url[4096], path[4096], file[4096];
    char build[4096], tmp[4096], dest[4096];

    if (argc != 2) {
        fprintf(stderr, "usage: emperor build PKG\n");
        return 1;
    }
    char *pkg = argv[1];

    snprintf(path, sizeof path, REPO "/%s/version", pkg);
    if (!read_line(path, version, sizeof version)) {
        fprintf(stderr, "error: no recipe for %s\n", pkg);
        return 1;
    }
    snprintf(build, sizeof build, BUILD "/%s", pkg);
    snprintf(tmp, sizeof tmp, BUILD "/%s.unpack", pkg);
    snprintf(dest, sizeof dest, PKGS "/%s", pkg);

    char *clean[] = { "rm", "-rf", build, tmp, dest, NULL };

    if (run(clean) != 0)
        return 1;
    mkdir(BUILD, 0755);
    mkdir(PKGS, 0755);
    mkdir(dest, 0755);

    snprintf(path, sizeof path, REPO "/%s/sources", pkg);
    if (read_line(path, url, sizeof url)) {
        char *slash = strrchr(url, '/');

        snprintf(file, sizeof file, SOURCES "%s", slash ? slash :"/");
        if (unpack(file, tmp, build) != 0)
            return 1;
    } else {
        mkdir(build, 0755);
    }

    snprintf(path, sizeof path, REPO "/%s/files/.", pkg);
    if (access(path, F_OK) == 0) {
        char *copy[] = { "cp", "-a", path, build, NULL };

        if (run(copy) != 0)
            return 1;
    }

    snprintf(path, sizeof path, REPO "/%s/build", pkg);
    char *script[] = { path, dest, NULL };

    if (chdir(build) != 0 || run(script) != 0) {
        fprintf(stderr, "error: %s failed to build\n", pkg);
        return 1;
    }
    printf("OK: %s %s built into %s\n", pkg, version, dest);
    return 0;
}
