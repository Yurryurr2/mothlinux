#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"

/* the system emperor works on */

const char *get_root(void)
{
    char *env = getenv("EMPEROR_ROOT");
    if (env != NULL)
        return env;
    return "/moth/root";
}

/* reads the first line of a file, returns 0 if there is no such file */

int read_line(const char *path, char *buf, int size)
{
    FILE *f = fopen(path, "r");

    if (f == NULL)
        return 0;
    if (fgets(buf, size, f) == NULL)
        buf[0] = '\0';
    fclose(f);
    buf[strcspn(buf, "\n")] = '\0';
    return 1;
}
