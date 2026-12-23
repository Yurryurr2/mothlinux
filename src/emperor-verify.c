#include <stdio.h>
#include <unistd.h>
#include "common.h"

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "usage: emperor verify FILE SHA256\n");
        return 1;
    }
    if (chdir(SOURCES) != 0) {
        perror(SOURCES);
        return 1;
    }

    FILE *p = popen("sha256sum -c >/dev/null 2>&1", "w");

    if (p == NULL) {
        perror("sha256sum");
        return 1;
    }
    fprintf(p, "%s  %s\n", argv[2], argv[1]);

    if (pclose(p) != 0) {
        fprintf(stderr, "error: checksum mismatch for %s\n", argv[1]);
        return 1;
    }
    printf("OK: %s\n", argv[1]);
    return 0;
}

