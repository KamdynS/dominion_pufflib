CC ?= clang
CFLAGS = -O2 -march=native -Wall -Wextra -Wno-unused-function -std=gnu11

all: sim test_rules

sim: sim.c dominion.h bots.h
	$(CC) $(CFLAGS) sim.c -o $@

test_rules: test_rules.c dominion.h bots.h
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined test_rules.c -o $@

test: test_rules
	./test_rules

clean:
	rm -f sim test_rules

.PHONY: all test clean
