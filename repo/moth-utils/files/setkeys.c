/* reads a keymap from stdin and gives it to the linux console */
#include <fcntl.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <wchar.h>
#include <linux/kd.h>
#include <linux/keyboard.h>

static int fd;

static int set(int table, int key, int value)
{
  struct kbentry e = { table, key, value };
  return ioctl(fd, KDSKBENT, &e);
}

/* letters get their own type, so that caps lock works */
static int isletter(int c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
    || (c >= 0xc0 && c <= 0xfe && c != 0xd7 && c != 0xdf && c != 0xf7);
}

/* turns one UTF-8 character into the number the kernel wants */
static int code(const char *s)
{
  wchar_t c;

  if (strcmp(s, "none") == 0 || mbtowc(&c, s, strlen(s)) < 1)
    return K_HOLE;
  if (c > 0xff)
    return c ^ 0xf000;
  return isletter(c) ? K(KT_LETTER, c) : K(KT_LATIN, c);
}

int main(void)
{
  char plain[16], shift[16], altgr[16];
  int key, bad = 0;

  setlocale(LC_CTYPE, "C.UTF-8");
  fd = open("/dev/tty0", O_RDWR);
  if (fd < 0) {
    perror("setkeys: /dev/tty0");
    return 1;
  }
  while (scanf("%d %15s %15s %15s", &key, plain, shift, altgr) == 4) {
    bad |= set(K_NORMTAB, key, code(plain));
    bad |= set(K_SHIFTTAB, key, code(shift));
    bad |= set(2, key, code(altgr));
    if (plain[0] >= 'a' && plain[0] <= 'z') {
      bad |= set(4, key, plain[0] & 0x1f);          /* ctrl */
      bad |= set(8, key, K(KT_META, plain[0]));     /* alt */
    }
  }
  if (bad) {
    perror("setkeys");
    return 1;
  }
  return 0;
}
