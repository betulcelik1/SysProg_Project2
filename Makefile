CC = gcc
CPPFLAGS = -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2
OBJ = $(patsubst %.c,%.o,$(wildcard src/*.c))

.PHONY: all clean test experiment
all: minishell

minishell: $(OBJ)
	$(CC) $(CFLAGS) $^ -o $@

src/%.o: src/%.c $(wildcard include/*.h)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

tests/probe: tests/probe.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -o $@

test: minishell tests/probe
	bash tests/test_suite.sh

experiment: minishell tests/probe
	bash tests/e1.sh

clean:
	rm -f src/*.o minishell tests/probe
