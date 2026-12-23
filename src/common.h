#define DB "/var/db/emperor"
#define REPO "/moth/repo"

const char *get_root(void);
int read_line(const char *path, char *buf, int size);
int has_line(const char *path, const char *text);
int count_lines(const char *path);
int used_elsewhere(const char *root, const char *pkg, const char *file);
