# Which compiler to use
CC = gcc
# Compiler flags
# -fno-strict-aliasing keeps -O2 from miscompiling code that reads the same
# bytes as different types.
CFLAGS = -I. -O2 -fno-strict-aliasing -g -Wall -Werror=vla
# The allocator library
LIBSO = libvm.so
# Every .c file in this directory is part of the library
SRCS = $(wildcard *.c)
OBJS = $(SRCS:.c=.o)
# Every .c file in tests/ is a test program, built into tests/bin/
TEST_SRCS = $(wildcard tests/*.c)
TEST_BINS = $(patsubst tests/%.c,tests/bin/%,$(TEST_SRCS))

# Default Make recipe: the library and all tests
default: $(LIBSO) $(TEST_BINS)

%.o: %.c $(wildcard *.h)
	$(CC) -c $(CFLAGS) -fpic $< -o $@

$(LIBSO): $(OBJS)
	$(CC) -shared $(CFLAGS) -o $@ $(OBJS)

tests/bin/%: tests/%.c $(LIBSO) vmlib.h
	@mkdir -p tests/bin
	$(CC) $(CFLAGS) -o $@ $< -L. -lvm -Wl,-rpath,'$$ORIGIN/../..'

# Clean recipe: removes all build artifacts
clean:
	$(RM) $(OBJS) $(LIBSO)
	$(RM) -r tests/bin

.PHONY: default clean
