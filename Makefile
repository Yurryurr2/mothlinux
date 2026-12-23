all: $(patsubst src/%.c,bin/%,$(wildcard src/emperor*.c))

bin/%: src/%.c src/common.c src/common.h ; gcc -Wall -Wextra -o $@ $< src/common.c
