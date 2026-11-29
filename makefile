CC=gcc

srcs=$(wildcard src/*.c)
objs=$(srcs:src/%.c=build/%.o)

.PHONY: all
all: $(objs)

.PHONY: clean
clean:
	rm -rf build/*

build/%.o : src/%.c
	$(CC) $^ -c -g -o $@ -I.
