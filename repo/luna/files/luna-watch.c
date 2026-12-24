/* luna-watch keeps the services in /etc/luna/services running */

#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#define SERVICES "/etc/luna/services"
#define OFF "/etc/luna/off"
#define RUN "/run/luna"
#define MAX 64

static char names[MAX][256];
static pid_t pids[MAX];            /* 0 = not running */
static int count;
static sigset_t signals;

/* starts one service, its number is saved in /run/luna */

static pid_t start(char *name)
{
    char path[512];
    char *argv[] = { path, NULL };
    pid_t pid = fork();

    if (pid == 0) {
        snprintf(path, sizeof path, SERVICES "/%s", name);
        sigprocmask(SIG_UNBLOCK, &signals, NULL);
        prctl(PR_SET_PDEATHSIG, SIGKILL);
        setsid();
        execv(path, argv);
        perror(path);
        _exit(127);
    }
    if (pid < 0)
        return 0;
    snprintf(path, sizeof path, RUN "/%s", name);
    FILE *f = fopen(path, "w");

    if (f != NULL) {
        fprintf(f, "%d\n", pid);
        fclose(f);
    }
    return pid;
}

/* adds the services that aren't in the list yet */

static void look(void)
{
    struct dirent *d;
    DIR *dir = opendir(SERVICES);
    int i;

    if (dir == NULL) {
        perror(SERVICES);
        return;
    }
    while (count < MAX && (d = readdir(dir)) != NULL) {
        if (strchr(d->d_name, '.') != NULL)
            continue;
        for (i = 0; i < count; i++)
            if (strcmp(names[i], d->d_name) == 0)
                break;
        if (i == count)
            strcpy(names[count++], d->d_name);
    }
    closedir(dir);
}

/*stops everything, the kernel kills what's left when luna-watch ends */

static void stop (void)
{
    for (int i = 0; i < count; i++)
        if (pids[i] != 0)
            kill(pids[i], SIGTERM);
    sleep(2);
}

/* checks if a service should run */

static int wanted (char *name)
{
    char path[512];

    snprintf(path, sizeof path, OFF "/%s", name);
    if (access(path, F_OK) == 0)
        return 0;
    snprintf(path, sizeof path, SERVICES "/%s", name);
    return access(path, X_OK) == 0;
}

int main(void)
{
    pid_t pid;
    int i, sig;

    sigemptyset(&signals);
    sigaddset(&signals, SIGCHLD);
    sigaddset(&signals, SIGHUP);
    sigaddset(&signals, SIGTERM);
    sigprocmask(SIG_BLOCK, &signals, NULL);

    while(1) {
        look();
        for (i = 0; i < count; i++) {
            if (pids[i] == 0 &&  wanted(names[i]))
                pids[i] = start(names[i]);
            else if (pids[i] != 0 && !wanted(names[i]))
                kill(pids[i], SIGTERM);
        }

        sigwait(&signals, &sig);
        if (sig == SIGTERM) {
            stop();
            return 0;
        }
        while ((pid = waitpid(-1, NULL, WNOHANG)) > 0)
            for (i = 0; i < count; i++)
                if (pids[i] == pid)
                    pids[i] = 0;
        if (sig == SIGCHLD)
            sleep(1);
    }
}
