#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/wait.h>
#include <unistd.h>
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

/* checks if a file contains exactly this line */

int has_line(const char *path, const char *text)
{
    FILE *f = fopen(path, "r");
    char line[4096];
    int found = 0;

    if (f == NULL)
        return 0;
    while (!found && fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        if (strcmp(line, text) == 0)
            found = 1;
    }
    fclose(f);
    return found;
}

/* counts the lines of a file */

int count_lines(const char *path)
{
    FILE *f = fopen(path, "r");
    int count = 0;
    int c;

    if (f == NULL)
        return 0;
    while ((c = fgetc(f)) != EOF)
        if (c == '\n')
            count++;
    fclose(f);
    return count;
}

/* checks if another package has this file too */

int used_elsewhere(const char *root, const char *pkg, const char *file)
{
    char path[4096];
    struct dirent *d;
    int found = 0;

    snprintf(path, sizeof path, "%s" DB, root);
    DIR *dir = opendir(path);

    if (dir == NULL)
        return 0;
    while (!found && (d = readdir(dir)) != NULL) {
        if (strcmp(d->d_name, pkg) == 0)
            continue;
        snprintf(path, sizeof path, "%s" DB "/%s/manifest", root, d->d_name);
        found = has_line(path, file);
    }
    closedir(dir);
    return found;
}

/* runs a program and waits for it, returns 0 if it worked */

int run(char *argv[])
{
    int status;
    pid_t pid = fork();

    if (pid == 0) {
        execvp(argv[0], argv);
        perror(argv[0]);
        _exit(127);
    }
    if (pid < 0 || waitpid(pid, &status, 0) < 0)
        return 1;
    return status != 0;
}
