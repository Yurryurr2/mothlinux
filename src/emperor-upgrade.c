#include <stdio.h>
#include <string.h>
#include "common.h"

/* installs everything that emperor-outdated lists */

int main(void)
{
    char *install[500] = { "emperor", "install" };
    char line[4096];
    int count = 2;
    FILE *p = popen("emperor-outdated", "r");

    if (p == NULL) {
        perror("emperor-outdated");
        return 1;
    }
    while (count < 499 && fgets(line, sizeof line, p) != NULL) {
        line[strcspn(line, " ")] = '\0';
        install[count] = strdup(line);
        count++;
    }
    if (pclose(p) != 0)
        return 1;

    if (count == 2) {
        printf("OK: everything is up to date\n");
        return 0;
    }
    return run(install);
}
