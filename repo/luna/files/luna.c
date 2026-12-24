/* luna, first process of mothlinux (PID1) */

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/reboot.h>
#include <sys/wait.h>
#include <unistd.h>

static sigset_t signals;

/* starts a program and returns its process numeber */

static pid_t start (char *argv[])
{
    pid_t pid;

    while ((pid = fork()) < 0)
        sleep(1);
    if (pid == 0) {
        sigprocmask(SIG_UNBLOCK, &signals, NULL);
        execvp(argv[0], argv);
        perror(argv[0]);
        _exit(127);
    }
    return pid;
}

/*stops everything, then powers the computer off or restarts it */

static void down(pid_t services, int how)
{
    char *shutdown[] = { "/etc/luna/shutdown", NULL };

    puts("luna: shutting down");
    kill(services, SIGTERM);
    waitpid(start(shutdown), NULL, 0);
    sync();
    reboot(how);
}

int main(void)
{
    char *boot[] = { "/etc/luna/boot", NULL };
    char *watch[] = { "luna-watch", NULL };
    pid_t pid, services;
    int sig;

    if (getpid() != 1) {
        fprintf(stderr, "luna: only the kernel can start me, sorry!\n");
        return 1;
    }
    setenv("PATH", "/usr/bin:/usr/sbin:/bin:/sbin", 1);

    sigemptyset(&signals);
    sigaddset(&signals, SIGUSR1);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGCHLD);
    sigprocmask(SIG_BLOCK, &signals, NULL);

    puts("luna: starting up");
    waitpid(start(boot), NULL, 0);
    services = start(watch);

    while (1) {
        sigwait(&signals, &sig);
        if (sig == SIGUSR1)
            down(services, RB_POWER_OFF);
        if (sig == SIGINT)
            down(services, RB_AUTOBOOT);
        while ((pid = waitpid(-1, NULL, WNOHANG)) > 0) {
            if (pid == services) {
                sleep(1);
                services = start(watch);
            }
        }
    }
}
