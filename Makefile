all: $(patsubst src/%.c,build/%,$(wildcard src/emperor-*.c))

build/%: src/%.c src/common.c src/common.h ; gcc -Wall -Wextra -o $@ $< src/common.c
