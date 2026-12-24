/* luna-service lists the services of luna and turns them on and off */

#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SERVICES "/etc/luna/services"
#define OFF "/etc/luna/off"
#define RUN "/run/luna"

/* reads the process number of a service and returns 0 if there is none */

static int get_pid(char *name)
{
    char path[512];
    int pid = 0;

    snprintf(path, sizeof path, RUN "/%s", name);
    FILE *f = fopen(path, "r");

    if (f != NULL) {
        if (fscanf(f, "%d", &pid) != 1)
            pid = 0;
        fclose(f);
    }
    return pid;
}

/* shows all services */

static int list(void)
{
    struct dirent **dir;
    char path[512];
    int count = scandir(SERVICES, &dir, NULL, alphasort);

    for (int i = 0; i < count; i++) {
        char *name = dir[i]->d_name;

        if (strchr(name, '.') != NULL)
            continue;
        snprintf(path, sizeof path, OFF "/%s", name);
        if (access(path, F_OK) == 0)
            printf("%s off\n", name);
        else
            printf("%s on, PID %d\n", name, get_pid(name));
    }
    return count < 0;
}

/* sends a signal but never to PID1 or to everybody */

static int tell(int pid, int sig)
{
    if (pid < 2 || kill(pid, sig) != 0) {
        fprintf(stderr, "error: cannot reach the process\n");
        return 1;
    }
    return 0;
}

/* tells luna-watch to look again */

static int look_again(void)
{
    FILE *p = popen("pidof luna-watch", "r");
    int pid = 0;

    if (p != NULL) {
        if (fscanf(p, "%d", &pid) != 1)
            pid = 0;
        pclose(p);
    }
    return tell(pid, SIGHUP);
}

int main(int argc, char *argv[])
{
    char path[512];

    if (argc == 2 && strcmp(argv[1], "list") == 0)
        return list();
    if (argc != 3) {
        fprintf(stderr, "usage: luna-service list | on NAME | off NAME | restart NAME\n");
        return 1;
    }

    snprintf(path, sizeof path, SERVICES "/%s", argv[2]);
    if (strchr(argv[2], '/') != NULL || access(path, F_OK) != 0) {
        fprintf(stderr, "error: no service %s\n", argv[2]);
        return 1;
    }
    snprintf(path, sizeof path, OFF "/%s", argv[2]);

    if (strcmp(argv[1], "restart") == 0)
        return tell(get_pid(argv[2]), SIGTERM);
    if (strcmp(argv[1], "on") == 0) {
        remove(path);
        return look_again();
    }
    if (strcmp(argv[1], "off") == 0) {
        mkdir(OFF, 0755);
        FILE *f = fopen(path, "w");

        if (f == NULL) {
            perror(path);
            return 1;
        }
        fclose(f);
        return look_again();
    }
    fprintf(stderr, "error: unknown command %s\n", argv[1]);
    return 1;
}
