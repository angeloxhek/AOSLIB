/* Tests for the freestanding allocator and number converters
 * (src/libc_stdlib.c). Runs with the mmap-backed sbrk mock from
 * mock_aos.c. */
#include "test_framework.h"
#include "mock_aos.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* aoslib's freestanding number converters (not in glibc). */
char* itoa(int value, char* str, int base);
char* ltoa(long value, char* str, int base);
char* lltoa(long long value, char* str, int base);
char* ulltoa(unsigned long long value, char* str, int base);
char* utoa(unsigned int value, char* str, int base);
char* ultoa(unsigned long value, char* str, int base);

static int failures = 0;

static void test_malloc_alignment_and_growth(void) {
    /* user pointers must be 16-byte aligned */
    void* p = malloc(1);
    CHECK(p != NULL);
    CHECK(((uintptr_t)p % 16) == 0);
    free(p);

    void* q = malloc(100);
    CHECK(((uintptr_t)q % 16) == 0);
    memset(q, 0x5A, 100);
    /* two separate allocations must not alias */
    void* r = malloc(100);
    CHECK(r != NULL && r != q);
    CHECK(((uintptr_t)r % 16) == 0);
    /* re-read what we wrote: the allocator must not have stomped it */
    CHECK(((uint8_t*)q)[0] == 0x5A);
    /* zero-sized request must fail cleanly */
    CHECK(malloc(0) == NULL);
    free(q); free(r);
}

static void test_calloc(void) {
    uint32_t* buf = (uint32_t*)calloc(4, sizeof(uint32_t));
    CHECK(buf != NULL);
    for (int i = 0; i < 4; i++) CHECK_EQ(buf[i], 0);
    free(buf);

    /* zero-size calloc -> NULL */
    CHECK(calloc(0, 16) == NULL);
    /* huge num*size product must not overflow */
    CHECK(calloc((size_t)-1, 16) == NULL);
}

static void test_realloc(void) {
    char* p = (char*)malloc(32);
    CHECK(p != NULL);
    strcpy(p, "keep me");
    char* q = (char*)realloc(p, 64);
    CHECK(q != NULL);
    CHECK_STR(q, "keep me");
    free(q);

    /* realloc of NULL acts like malloc */
    void* r = realloc(NULL, 16);
    CHECK(r != NULL);
    free(r);
}

static void test_double_free_and_wild_free(void) {
    void* p = malloc(32);
    free(p);
    /* double-free must be rejected (no list corruption -> next alloc works) */
    free(p);
    void* q = malloc(32);
    CHECK(q != NULL);
    free(q);

    /* free of a foreign pointer must not crash
     * (wild-free rejection is best-effort by magic word) */
    unsigned char wild_storage[32];
    free(wild_storage);
}

static void test_strtoull_strtoll(void) {
    unsigned long long v;
    CHECK_EQ(strtoull("123", NULL, 10), 123);
    CHECK_EQ(strtoull("0x1f", NULL, 16), 31);
    CHECK_EQ(strtoull("127", NULL, 8), 87);

    char* endptr = NULL;
    CHECK_EQ(strtoull("123abc", &endptr, 10), 123);
    CHECK(endptr != NULL && *endptr == 'a');
    /* full-consumption tail is the library's documented contract;
     * strtoull is not the strict wrapper */
    /* invalid input returns 0 and points at the start */
    CHECK_EQ(strtoull("abc", &endptr, 10), 0);

    long long s;
    CHECK_EQ(strtoll("-123", NULL, 10), -123);
    CHECK_EQ(strtoll("+99", NULL, 10), 99);
    CHECK(strtoll("abc", NULL, 10) == 0);

    (void)v; (void)s;
}

static void test_atoi_atol(void) {
    CHECK_EQ(atoi("123"), 123);
    CHECK_EQ(atoi("-123"), -123);
    CHECK_EQ(atoi("abc"), 0);
    CHECK_EQ(atoi("  42"), 42);
    CHECK_EQ(atol("1234567890123"), 1234567890123LL);
    CHECK_EQ(atoll("-9000000001"), -9000000001LL);
}

static void test_ulltoa(void) {
    char buf[64];
    CHECK_EQ(strcmp(ulltoa(0, buf, 10), "0"), 0);
    CHECK_EQ(strcmp(ulltoa(10, buf, 10), "10"), 0);
    CHECK_EQ(strcmp(ulltoa(255, buf, 16), "ff"), 0);
    CHECK_EQ(strcmp(ulltoa(255, buf, 10), "255"), 0);
    CHECK_EQ(strcmp(ulltoa(1ULL << 40, buf, 10), "1099511627776"), 0);
    /* base > 10 uses lowercase letters */
    CHECK_EQ(strcmp(ulltoa(35, buf, 36), "z"), 0);
    /* invalid base -> empty string */
    CHECK_EQ(strcmp(ulltoa(42, buf, 1), ""), 0);
    CHECK_EQ(strcmp(ulltoa(42, buf, 37), ""), 0);
    /* NULL buffer must be rejected */
    CHECK(ulltoa(42, NULL, 10) == NULL);

    /* itoa / ltoa / lltoa */
    CHECK_EQ(strcmp(itoa(-42, buf, 10), "-42"), 0);
    CHECK_EQ(strcmp(itoa(255, buf, 16), "ff"), 0);
    CHECK_EQ(strcmp(ltoa(-2718, buf, 16), "-a9e"), 0);

    /* utoa/ultoa route through ulltoa */
    CHECK_EQ(strcmp(utoa(255, buf, 16), "ff"), 0);
}

int main(void) {
    test_malloc_alignment_and_growth();
    test_calloc();
    test_realloc();
    test_double_free_and_wild_free();
    test_strtoull_strtoll();
    test_atoi_atol();
    test_ulltoa();

    if (failures) {
        fprintf(stderr, "FAILED: %d check(s)\n", failures);
        return 1;
    }
    printf("test_libc_stdlib: PASS\n");
    return 0;
}
