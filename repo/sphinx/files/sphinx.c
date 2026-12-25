/* sphinx login programm */

#define _GNU_SOURCE
#include <grp.h>
#include <pwd.h>
#include <shadow.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define PATH "/usr/local/bin:/usr/bin:/bin:/usr/local/sbin:/usr/sbin:/sbin"

/* shows what's typed (1) or hides it (0) */
static void echo(int on)
{
    struct termios term;

    tcgetattr(0, &term);
    if (on)
        term.c_lflag |= ECHO;
    else
        term.c_lflag &= ~ECHO;
    tcsetattr(0, TCSAFLUSH, &term);
}

/* ask a question and saves the answer, returns 0 if it's too long */
static int ask(char *question, char *answer, int size)
{
    int length;

    printf("%s", question);
    fflush(stdout);
    length = read(0, answer, size);
    if (length <= 0)
        exit(1);
    if (answer[length - 1] != '\n')
        return 0;
    answer[length - 1] = '\0';
    return 1;
}

/* returns 1 if the password is right */
static int check(struct passwd *user, char *password)
{
    struct spwd *shadow;
    char *hash = user->pw_passwd;
    char *result;

    if (strcmp(hash, "x") == 0) {
        shadow = getspnam(user->pw_name);
        if (shadow == NULL)
            return 0;
        hash = shadow->sp_pwdp;
    }
    if (hash[0] == '\0' || hash[0] == '!' || hash[0] == '*')
        return 0;
    result = crypt(password, hash);
    return result != NULL && strcmp(result, hash) == 0;
}

/* becomes the user and starts the shell */
static void start(struct passwd *user)
{
    char *shell = user->pw_shell;
    char *term = getenv("TERM");

    if (shell[0] == '\0')
        shell = "/bin/sh";
    if (fchown(0, user->pw_uid, user->pw_gid) != 0
        || initgroups(user->pw_name, user->pw_gid) != 0
        || setgid(user->pw_gid) != 0
        || setuid(user->pw_uid) != 0) {
        perror("sphinx");
        exit(1);
    }

    clearenv();
    if (term != NULL)
        setenv("TERM", term, 1);
    setenv("HOME", user->pw_dir, 1);
    setenv("SHELL", shell, 1);
    setenv("USER", user->pw_name, 1);
    setenv("LOGNAME", user->pw_name, 1);
    setenv("PATH", PATH, 1);

    if (chdir(user->pw_dir) != 0) {
        perror(user->pw_dir);
        chdir("/");
    }
    execl(shell, shell, "-l", NULL);
    perror(shell);
    exit(1);
}

int main(void)
{
    struct passwd *user;
    char host[65] = "";
    char name[64], password[128];
    int fits, right;

    if (!isatty(0) || geteuid() != 0) {
        fprintf(stderr, "sphinx: only root can start me, sorry!\n");
        return 1;
    }
    gethostname(host, sizeof host - 1);

    while (1) {
        echo(1);
        printf("%s ", host);
        if (!ask("login: ", name, sizeof name) || name[0] == '\0')
            continue;

        echo(0);
        fits = ask("password: ", password, sizeof password);
        echo(1);
        puts("");

        user = getpwnam(name);
        right = fits && user != NULL && check(user, password);
        explicit_bzero(password, sizeof password);
        if (right) {
            printf("welcome, %s\n", user->pw_name);
            start(user);
        }
        sleep(2);
        if (fits)
            puts("sphinx: wrong name or password.");
        else
            puts("sphinx: too long, a password has 127 characters or less.");
    }
}
