# Host-side unit tests for aoslib libc/aos helpers.
#
# Test files and mock_aos.c are compiled against the host glibc
# headers (with the aos/ tree exposed read-only via a symlink).
# The native aoslib sources (libc_*.c, aos_utils.c) are compiled in
# freestanding mode — the same way the OS image builds them — so the
# exact code that ships to the OS is what gets exercised.
#
#   make            # build all test binaries
#   make test       # run all tests
#   make clean

AOSLIB  := ../..
HOST    := .
AOS_INC := -I$(HOST)/include
AOS_STD := $(AOSLIB)/include

CC      ?= gcc
HOST_CFLAGS := -g -O1 -Wall -Wextra -std=c11 -fsanitize=address -fPIC -D_GNU_SOURCE
# native sources are compiled freestanding exactly like the OS build
# (no ASan: mixing -fsanitize=address into the freestanding native
# objects segfaults the host binary in this toolchain)
FREE_CFLAGS := -g -O1 -Wall -Wextra -std=c11 -nostdinc

# native objects (freestanding, like the OS build)
LIBC_STDLIB  := libc_stdlib.o
LIBC_STRING  := libc_string.o
LIBC_STRINGS := libc_strings.o
LIBC_CTYPE   := libc_ctype.o
AOS_UTILS    := aos_utils.o
HAL_ASM      := hal_asmlib.o
# host object (glibc environment)
MOCK         := mock_aos.o

TESTS := test_libc_string test_libc_ctype test_libc_stdlib test_aos_utils test_hal

.PHONY: all test clean includes

all: $(TESTS)

# The test harness compiles the aos/ headers read-only via a symlink;
# keep it out of git (it is a local build artifact).
includes:
	mkdir -p $(HOST)/include
	ln -sfn ../../../include/aos $(HOST)/include/aos

# ---- native objects (freestanding) ----
$(LIBC_STDLIB): $(AOSLIB)/src/libc_stdlib.c
	$(CC) $(FREE_CFLAGS) -I$(AOS_STD) -c $< -o $@

$(LIBC_STRING): $(AOSLIB)/src/libc_string.c
	$(CC) $(FREE_CFLAGS) -I$(AOS_STD) -c $< -o $@

$(LIBC_STRINGS): $(AOSLIB)/src/libc_strings.c
	$(CC) $(FREE_CFLAGS) -I$(AOS_STD) -c $< -o $@

$(LIBC_CTYPE): $(AOSLIB)/src/libc_ctype.c
	$(CC) $(FREE_CFLAGS) -I$(AOS_STD) -c $< -o $@

$(AOS_UTILS): $(AOSLIB)/src/aos_utils.c
	$(CC) $(FREE_CFLAGS) -I$(AOS_STD) -c $< -o $@

$(HAL_ASM): $(AOSLIB)/src/arch/x86_64/hal_asmlib.c
	$(CC) $(FREE_CFLAGS) -I$(AOS_STD) -c $< -o $@

# ---- test objects (glibc) ----
%.o: $(HOST)/%.c $(HOST)/test_framework.h includes
	$(CC) $(HOST_CFLAGS) $(AOS_INC) -I$(HOST) -c $< -o $@

$(MOCK): $(HOST)/mock_aos.c $(HOST)/mock_aos.h includes
	$(CC) $(HOST_CFLAGS) $(AOS_INC) -I$(HOST) -c $< -o $@

# ---- test binaries ----
test_libc_string: test_libc_string.o $(LIBC_STRING) $(LIBC_STRINGS) $(MOCK)
	$(CC) $(HOST_CFLAGS) $^ -o $@

test_libc_ctype: test_libc_ctype.o $(LIBC_CTYPE) $(LIBC_STRINGS) $(MOCK)
	$(CC) $(HOST_CFLAGS) $^ -o $@

test_libc_stdlib: test_libc_stdlib.o $(LIBC_STDLIB) $(LIBC_STRING) $(LIBC_STRINGS) $(LIBC_CTYPE) $(MOCK)
	$(CC) $(HOST_CFLAGS) $^ -o $@

test_aos_utils: test_aos_utils.o $(AOS_UTILS) $(LIBC_STDLIB) $(LIBC_STRING) $(LIBC_STRINGS) $(LIBC_CTYPE) $(MOCK)
	$(CC) $(HOST_CFLAGS) $^ -o $@

test_hal: test_hal.o $(HAL_ASM)
	$(CC) $(HOST_CFLAGS) $^ -o $@

test: all
	@status=0; for t in $(TESTS); do echo "=== $$t"; ./$$t || status=1; done; \
	  if [ $$status -ne 0 ]; then echo "FAILED"; exit 1; fi; echo "ALL TESTS PASSED"

clean:
	rm -f $(TESTS) $(LIBC_STDLIB) $(LIBC_STRING) $(LIBC_STRINGS) $(LIBC_CTYPE) $(AOS_UTILS) $(HAL_ASM) $(MOCK) *.o
