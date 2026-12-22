/* asks the terminal for its size and tell the kernel idk man */
#include <stdio.h>
#include <termios.h>
#include <unistd.h>
#include <sys/ioctl.h>

int main(void)
{
  struct termios old, raw;
  struct winsize ws = {0};
  int rows, cols;

  if (tcgetattr(0, &old) != 0) {
    fprintf(stderr, "resize: not a terminal\n");
    return 1;
  }
  raw = old;
  raw.c_lflag &= ~(ICANON | ECHO);
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 10;
  tcsetattr(0, TCSANOW, &raw);

/* save cursor, jump far down right, ask where we are, restore cursor */
  printf("\0337\033[999;999H\033[6n\0338");
  fflush(stdout);

  if (scanf("\033[%d;%dR", &rows, &cols) != 2) {
    tcsetattr(0, TCSANOW, &old);
    fprintf(stderr, "resize: no answer from terminal\n");
    return 1;
  }
  tcsetattr(0, TCSANOW, &old);

  ws.ws_row = rows;
  ws.ws_col = cols;
  ioctl(0, TIOCSWINSZ, &ws);
  printf("COLUMNS=%d;LINES=%d;export COLUMNS LINES;\n", cols, rows);
  return 0;
}
