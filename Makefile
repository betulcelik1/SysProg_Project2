CC = gcc
CPPFLAGS = -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2
OBJ = $(patsubst %.c,%.o,$(wildcard src/*.c))

.PHONY: all clean test experiment experiment-e1 experiment-s2 experiment-e4
all: minishell

minishell: $(OBJ)
	$(CC) $(CFLAGS) $^ -o $@

src/%.o: src/%.c $(wildcard include/*.h)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

tests/probe: tests/probe.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -o $@

tests/unlink_open_test: tests/unlink_open_test.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -o $@

test: minishell tests/probe tests/unlink_open_test
	bash tests/test_suite.sh

experiment-e1: minishell tests/probe
	bash tests/e1.sh

experiment-s2: minishell
	bash tests/e2_e3.sh

experiment-e4: minishell
	bash tests/e4.sh

experiment: experiment-e1 experiment-s2 experiment-e4

clean:
	rm -f src/*.o minishell tests/probe tests/unlink_open_test
