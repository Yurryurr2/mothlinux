/* io shows if and how we're connected */

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <stdio.h>
#include <string.h>
#define RESOLV "/etc/resolv.conf"

static char *text(struct sockaddr *a)
{
    return inet_ntoa(((struct sockaddr_in *)a)->sin_addr);
}
/* shows the gateway of a card, route to 0.0.0.0 */
static void gateway(char *card)
{
    FILE *f = fopen("/proc/net/route", "r");
    char line[256], name[IFNAMSIZ];
    struct in_addr to, gate;

    while (f != NULL && fgets(line, sizeof line, f) != NULL)
        if (sscanf(line, "%15s %x %x",  name, &to.s_addr, &gate.s_addr) == 3
            && strcmp(name,card) == 0 && to.s_addr == 0)
            printf("  gateway  %s\n", inet_ntoa(gate));
    if (f != NULL)
        fclose(f);
}

/* shows who we ask for names */
static void names(void)
{
    FILE *f = fopen(RESOLV, "r");
    char line[256], server[64];

    while (f != NULL && fgets(line, sizeof line, f) != NULL)
        if (sscanf(line, "nameserver %63s", server) == 1)
            printf("  dns      %s\n", server);
    if (f != NULL)
        fclose(f);
}
int main(void)
{
    struct ifaddrs *list, *a;
    int found = 0;

    if (getifaddrs(&list) != 0) {
        perror("io");
        return 1;
    }
    for (a = list; a != NULL; a = a->ifa_next) {
        if (a->ifa_addr == NULL || a->ifa_addr->sa_family != AF_INET
            || a->ifa_flags & IFF_LOOPBACK || !(a->ifa_flags & IFF_RUNNING))
            continue;
        found = 1;
        printf("%s is connected\n", a->ifa_name);
        printf("  address  %s\n", text(a->ifa_addr));
        gateway(a->ifa_name);
    }
    freeifaddrs(list);
    if (!found) {
        puts ("not connected");
        return 1;
    }
    names();
    return 0;
}
