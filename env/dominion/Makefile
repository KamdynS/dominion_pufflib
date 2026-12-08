CC ?= clang
CFLAGS = -O2 -march=native -Wall -Wextra -Wno-unused-function -std=gnu11
# Sanitizers for the rules tests. If your clang can't find its ASan runtime (outside the
# nix devShell), use `make CC=gcc test` or `make SAN= test`.
SAN ?= -fsanitize=address,undefined

all: sim test_rules libdominion.so

sim: sim.c dominion.h bots.h
	$(CC) $(CFLAGS) sim.c -o $@

test_rules: test_rules.c dominion.h bots.h
	$(CC) $(CFLAGS) -g $(SAN) test_rules.c -o $@

test: test_rules
	./test_rules

clean:
	rm -f sim test_rules libdominion.so

.PHONY: all test clean

libdominion.so: capi.c dominion_env.h dominion.h bots.h
	$(CC) $(CFLAGS) -shared -fPIC capi.c -o $@ -lm
