CC=gcc

srcs=$(wildcard src/*.c)
objs=$(srcs:src/%.c=build/%.o)
exe=build/infinisweeper

.PHONY: all
all: $(objs) $(exe)

.PHONY: clean
clean:
	rm -rf build/*

build/%.o : src/%.c
	$(CC) $^ -c -g -o $@ -I.

$(exe) : $(objs)
	$(CC) $^ -lm -o $@
