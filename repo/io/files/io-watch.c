/* io-watch gets the network address from the router (DHCP) and keeps it */

#include <arpa/inet.h>
#include <net/if.h>
#include <net/if_arp.h>
#include <net/route.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define RESOLV "/etc/resolv.conf"
#define MAGIC htonl(0x63825363)
#define HEADER 240                  /* bytes before the options */

enum { DISCOVER = 1, OFFER, REQUEST, ACK = 5, NAK };

/* one DHCP message, RFC 2131 says what goes where */

struct packet {
    uint8_t op, type, length, hops;
    uint32_t id;
    uint16_t seconds, flags;
    uint32_t mine, yours, next, relay;
    uint8_t hardware[16];
    char unused[192];
    uint32_t magic;
    uint8_t options [312];
};

struct lease {
    uint32_t address, mask, gateway, dns[2], server, seconds;
};

static char card[IFNAMSIZ];
static uint8_t hardware[6];
static uint32_t id;
static int control;

/* seconds since the boot, also counts while the computer sleeps */

static long now(void)
{
    struct timespec t;

    clock_gettime(CLOCK_BOOTTIME, &t);
    return t.tv_sec;
}

/*switches a card on [1] or off [0] */

static void power(char *name, int on)
{
    struct ifreq r = { 0 };

    strcpy(r.ifr_name, name);
    ioctl(control, SIOCGIFFLAGS, &r);
    if (on)
        r.ifr_flags |= IFF_UP;
    else
        r.ifr_flags &= ~IFF_UP;
    ioctl(control, SIOCSIFFLAGS, &r);
}

/* gives one address to the kernel, returns 0 if it worked */

static int set(int what, uint32_t address)
{
    struct ifreq r = { 0 };
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_addr.s_addr = address };

    strcpy(r.ifr_name, card);
    memcpy(&r.ifr_addr, &a, sizeof a);
    return ioctl(control, what, &r);
}

/* takes the address away and ends, luna-watch starts io_watch again */

static void quit(int sig)
{
    if (card[0] != '\0') {
        set(SIOCSIFADDR, 0);
        power(card, 0);
    }
    _exit(sig != SIGTERM);
}

/* switches all cards on and  takes the first one with a cable */

static int find(void)
{
    struct if_nameindex *list = if_nameindex();
    struct ifreq r;
    int i, found = 0;

    for (i = 0; list != NULL && list[i].if_index != 0 && !found; i++) {
        memset(&r, 0, sizeof r);
        strcpy(r.ifr_name, list[i].if_name);
        if (ioctl(control, SIOCGIFHWADDR, &r) != 0)
            continue;
        if (r.ifr_hwaddr.sa_family == ARPHRD_LOOPBACK)
            power(r.ifr_name, 1);
        if (r.ifr_hwaddr.sa_family != ARPHRD_ETHER)
            continue;
        power(r.ifr_name, 1);
        memcpy(hardware, r.ifr_hwaddr.sa_data, sizeof hardware);
        if (ioctl(control, SIOCGIFFLAGS, &r) != 0
            ||  !(r.ifr_flags & IFF_RUNNING))
            continue;
        strcpy(card, list[i].if_name);
        found = 1;
    }
    if_freenameindex(list);
    return found;
}

/* opens port 68 only for this card */

static int port(void)
{
    struct sockaddr_in here = { .sin_family = AF_INET, .sin_port = htons(68) };
    struct timeval second = { .tv_sec = 1 };
    int s =socket(AF_INET, SOCK_DGRAM, 0), yes = 1;

    if (s < 0
        || setsockopt(s, SOL_SOCKET, SO_BINDTODEVICE, card, sizeof card) != 0
        || setsockopt(s, SOL_SOCKET, SO_BROADCAST, &yes, sizeof yes) != 0
        || setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &second, sizeof second) != 0
        || bind(s, (struct sockaddr *)&here, sizeof here) != 0) {
        perror("io-watch: port 68");
        quit(0);
    }
    return s;
}

/* adds an option to a message, returns where the next one goes */
static uint8_t *add(uint8_t *to, int code, void *value, int size)
{
    to[0] = code;
    to[1] = size;
    memcpy(to + 2, value, size);
    return to + 2 + size;
}

/* sends a message to everyone, 'known' means the address is already ours */
static void say(int s, uint8_t type, struct lease *l, int known)
{
    struct sockaddr_in all = { .sin_family = AF_INET, .sin_port = htons(67),
                               .sin_addr.s_addr = INADDR_BROADCAST };
    struct packet p = { .op = 1, .type = 1, .length = 6, .id = id,
                        .magic = MAGIC };
    uint8_t *o = p.options;
    uint8_t want[] = { 1, 3, 6, 51 };

    memcpy(p.hardware, hardware, sizeof hardware);
    if (known)
        p.mine = l->address;
    else
        p.flags = htons(0x8000);
    o = add(o, 53, &type, 1);
    if (type == REQUEST && !known) {
        o = add(o, 50, &l->address, 4);
        o = add(o, 54, &l->server, 4);
    }
    o = add(o, 55, want, sizeof want);
    *o = 255;
    sendto(s, &p, sizeof p, 0, (struct sockaddr *)&all, sizeof all);
}

/* copies an option into value, returns 0 if it's missing or too short */

static int get(uint8_t *o, int left, int code, void *value, int size)
{
    int length;

    while (left >= 2 && o[0] != 255) {
        length = o[0] == 0 ? -1 : o[1];     /* 0 is only a filler byte */
        if (length + 2 > left || (o[0] == code && length < size))
            return 0;
        if (o[0] == code) {
            memcpy(value, o + 2, size);
            return 1;
        }
        o += length + 2;
        left -= length + 2;
    }
    return 0;
}


/* checks if the numbers from the router make sense */
static int sane(struct lease *l)
{
    uint32_t address = ntohl(l->address), rest = ~ntohl(l->mask);

    if (rest > 1 && ((address & rest) == 0 || (address & rest) == rest))
        return 0;                  /* means the whole network, not one card */
    return address >> 24 != 0 && address >> 24 != 127 && address >> 28 < 14
        && l->mask != 0 && (rest & (rest + 1)) == 0
        && l->seconds >= 60;
}

/* waits up to 4 seconds for the wanted answer, returns its type or 0 */

static int hear(int s, uint8_t want, struct lease *l)
{
    long end = now() + 4;
    struct sockaddr_in from;
    struct packet p;
    uint8_t type;

    while (now() < end) {
        socklen_t size = sizeof from;
        int left = (int)recvfrom(s, &p, sizeof p, 0,
                                 (struct sockaddr *)&from, &size) - HEADER;

        if (left <= 0 || from.sin_port != htons(67) || p.op != 2 || p.id != id
            || p.magic != MAGIC
            || memcmp(p.hardware, hardware, sizeof hardware) != 0
            || !get(p.options, left, 53, &type, 1))
            continue;
        if (type == NAK)
            return NAK;
        memset(l, 0, sizeof *l);
        l->address = p.yours;
        get(p.options, left, 1, &l->mask, 4);
        get(p.options, left, 3, &l->gateway, 4);
        if (!get(p.options, left, 6, l->dns, 8))
            get(p.options, left, 6, l->dns, 4);
        get(p.options, left, 51, &l->seconds, 4);
        l->seconds = ntohl(l->seconds);
        get(p.options, left, 54, &l->server, 4);
        if (type == want && sane(l))
            return type;
    }
    return 0;
}


/* one round with the router, 'known' means we only want to keep the address */

static int ask(struct lease *l, int known)
{
    int s = port(), type = 0;

    getrandom(&id, sizeof id, 0);
    if (!known) {
        say(s, DISCOVER, l, 0);
        type = hear(s, OFFER, l);
    }
    if (known || type == OFFER) {
        say(s, REQUEST, l, known);
        type = hear(s, ACK, l);
    }
    close(s);
    return type;
}


/* everything that isn't in our network goes to the gateway */

static void gateway(uint32_t address)
{
    struct rtentry r = { .rt_flags = RTF_UP | RTF_GATEWAY, .rt_dev = card };
    struct sockaddr_in a = { .sin_family = AF_INET };

    memcpy(&r.rt_dst, &a, sizeof a);
    memcpy(&r.rt_genmask, &a, sizeof a);
    a.sin_addr.s_addr = address;
    memcpy(&r.rt_gateway, &a, sizeof a);
    if (ioctl(control, SIOCADDRT, &r) != 0)
        perror("io-watch: gateway");
}

/* writes who knows the names, only numbers get in there */

static void names(uint32_t *dns)
{
    FILE *f = fopen(RESOLV ".new", "w");
    int i;

    if (f == NULL) {
        perror(RESOLV);
        return;
    }
    for (i = 0; i < 2; i++)
        if (dns[i] != 0)
            fprintf(f, "nameserver %s\n",
                    inet_ntoa((struct in_addr){ dns[i] }));
    if (fclose(f) != 0 || rename(RESOLV ".new", RESOLV) != 0)
        perror(RESOLV);
}

int main(void)
{
    struct lease mine, new;
    long end;
    int wait = 1;

    control = socket(AF_INET, SOCK_DGRAM, 0);
    signal(SIGTERM, quit);

    while (!find() || ask(&mine, 0) != ACK) {
        sleep(wait);
        if (wait < 32)
            wait *= 2;
    }
    if (set(SIOCSIFADDR, mine.address) != 0
        || set(SIOCSIFNETMASK, mine.mask) != 0) {
        perror("io-watch: address");
        quit(0);
    }
    if (mine.gateway != 0)
        gateway(mine.gateway);
    names(mine.dns);

    /* asks again at half time, then more often until the time is over */

    end = now() + mine.seconds;
    while (now() < end) {
        sleep((end - now()) / 2 + 1);
        new = mine;
        switch (ask(&new, 1)) {
        case ACK:
            if (new.address != mine.address || new.mask != mine.mask
                || new.gateway != mine.gateway)
                quit(0);
            names(new.dns);
            end = now() + new.seconds;
            break;
        case NAK:
            quit(0);
        }
    }
    quit(0);
}
