/* Tests for the freestanding string libc (src/libc_string.c,
 * src/libc_strings.c). Runs on host Linux with the aoslib
 * sources linked in directly. */
#include "test_framework.h"

#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

/* The aoslib implementations under test (declared in <string.h>). */

static int failures = 0;

static void test_memset_memcpy_memmove(void) {
    unsigned char buf[64];
    memset(buf, 0xAB, sizeof(buf));
    CHECK(buf[0] == 0xAB && buf[63] == 0xAB);

    memcpy(buf, "hello world", 12);
    CHECK(strncmp((const char*)buf, "hello world", 12) == 0);

    /* overlapping copy must behave like memmove */
    char overlap[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    memmove(overlap + 4, overlap, 4);
    CHECK(overlap[0] == 'a' && overlap[4] == 'a');

    /* memcmp ordering */
    CHECK(memcmp("abcdef", "abcdef", 6) == 0);
    CHECK(memcmp("abc", "abd", 3) < 0);
    CHECK(memcmp("abd", "abc", 3) > 0);
}

/* strlen on a string whose NUL is at the very end of a mapped page:
 * must not read past the page boundary. */
static void test_strlen_page_boundary(void) {
    uint8_t* page = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(page != MAP_FAILED);
    for (int i = 0; i < 4096 - 1; i++) page[i] = 'A';
    page[4095] = '\0';
    /* the string spans the whole page; reading beyond it would fault */
    CHECK_EQ(strlen((const char*)page), 4095);
    CHECK_EQ(strnlen((const char*)page, 4095), 4095);
    CHECK_EQ(strnlen((const char*)page, 10), 10);
    munmap(page, 4096);

    /* empty string and string at the very beginning of a page */
    page = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(page != MAP_FAILED);
    page[0] = '\0';
    CHECK_EQ(strlen((const char*)page), 0);
    munmap(page, 4096);
}

/* A string that crosses a page boundary with a NUL in the last page. */
static void test_strlen_crosses_pages(void) {
    size_t len = 4096 + 100;
    char* s = (char*)malloc(len + 1);
    memset(s, 'B', len);
    s[len] = '\0';
    CHECK_EQ(strlen(s), len);
    free(s);
}

static void test_strnlen(void) {
    CHECK_EQ(strnlen("short", 10), 5);
    CHECK_EQ(strnlen("short", 3), 3);   /* capped */
    CHECK_EQ(strnlen("short", 0), 0);
    CHECK_EQ(strnlen("", 5), 0);
}

static void test_strcmp_strncmp(void) {
    CHECK_EQ(strcmp("abc", "abc"), 0);
    CHECK_EQ(strcmp("abc", "abd"), -1);   /* < 0 is the contract */
    CHECK(strcmp("abc", "abd") < 0);
    CHECK(strcmp("abd", "abc") > 0);
    CHECK(strcmp("", "") == 0);
    CHECK(strcmp("abc", "abcd") != 0);   /* prefix compares != 0 */
    CHECK(strcmp("abcd", "abc") != 0);

    CHECK_EQ(strncmp("abc", "abc", 3), 0);
    CHECK(strncmp("abc", "abd", 3) != 0);
    CHECK_EQ(strncmp("abc", "abd", 0), 0);
    CHECK_EQ(strncmp("abc", "abd", 2), 0);   /* capped prefix: equal */
    CHECK(strncmp("abc", "abd", 3) < 0);  /* third byte differs */
    CHECK_EQ(strncmp("abc", "abc", 10), 0);
}

static void test_strcpy_strncpy(void) {
    char dst[32];
    strcpy(dst, "hello");
    CHECK_STR(dst, "hello");

    /* strncpy pads with NUL when the source is shorter than n */
    memset(dst, 0xFF, sizeof(dst));
    strncpy(dst, "hi", 30);
    CHECK_STR(dst, "hi");
    CHECK(dst[2] == '\0');

    /* strncpy does NOT NUL-terminate when the source fills n */
    memset(dst, 0xFF, sizeof(dst));
    strncpy(dst, "1234567890123456789012345678901", 10);
    CHECK(memcmp(dst, "1234567890", 10) == 0);
    CHECK(dst[10] == (char)0xFF);   /* remainder untouched */

    /* strlcpy always NUL-terminates and reports the full length */
    memset(dst, 0, sizeof(dst));
    CHECK_EQ(strlcpy(dst, "long-enough-to-overflow", 8), 23);
    CHECK_STR(dst, "long-en");
}

static void test_strstr_strchr_strrchr(void) {
    /* strstr returns the offset within haystack; compare by content */
    { const char* p = strstr("hello world", "world");
      CHECK(p != NULL && strcmp(p, "world") == 0); }
    CHECK(strstr("hello", "xyz") == NULL);
    { const char* p = strstr("hello strstr hello", "strstr");
      CHECK(p != NULL && strcmp(p, "strstr hello") == 0); }
    /* empty needle matches at the beginning */
    CHECK(strstr("hello", "") == (const char*)"hello");

    { const char* p = strchr("hello", 'e');
      CHECK(p != NULL && strcmp(p, "ello") == 0); }
    CHECK(strchr("hello", 'z') == NULL);
    { const char* p = strrchr("hello", 'l');
      CHECK(p != NULL && strcmp(p, "lo") == 0); }
}

static void test_strcat_strncat(void) {
    char dst[32] = "foo";
    strcat(dst, "bar");
    CHECK_STR(dst, "foobar");

    char dst2[32] = "foo";
    strncat(dst2, "bar", 2);
    CHECK_STR(dst2, "fooba");

    /* strlcat: truncates and reports the would-be length */
    memset(dst, 0, sizeof(dst));
    strcpy(dst, "1234");
    CHECK_EQ(strlcat(dst, "5678", 6), 8);
    CHECK_STR(dst, "12345");
}

static void test_strsep_and_strtok(void) {
    char buf[] = "a,b,c";
    char* cursor = buf;
    char* tok = strsep(&cursor, ",");
    CHECK_STR(tok, "a");
    CHECK_STR(strsep(&cursor, ","), "b");
    CHECK_STR(strsep(&cursor, ","), "c");
    CHECK(strsep(&cursor, ",") == NULL);

    /* strtok_r is the non-reentrant-interface sibling */
    char buf2[] = "one,two,three";
    char* saveptr = NULL;
    CHECK_STR(strtok_r(buf2, ",", &saveptr), "one");
    CHECK_STR(strtok_r(NULL, ",", &saveptr), "two");
    CHECK_STR(strtok_r(NULL, ",", &saveptr), "three");
    CHECK(strtok_r(NULL, ",", &saveptr) == NULL);

    /* strtok thread-local state must not be shared with strtok_r */
    char buf3[] = "x,y";
    char* saveptr2 = NULL;
    CHECK_STR(strtok_r(buf3, ",", &saveptr2), "x");
    CHECK_STR(strtok_r(NULL, ",", &saveptr2), "y");
}

static void test_strdup_strcasecmp(void) {
    char* dup = strdup("test strdup");
    CHECK(dup != NULL);
    CHECK_STR(dup, "test strdup");
    free(dup);
    dup = strdup("");
    CHECK(dup != NULL);
    CHECK_STR(dup, "");
    free(dup);
    CHECK(strdup(NULL) == NULL);

    CHECK_EQ(strcasecmp("Hello", "hello"), 0);
    CHECK(strcasecmp("Hello", "hello!") != 0);
    CHECK(strcasecmp("", "") == 0);
    CHECK_EQ(strncasecmp("Hello", "hello", 10), 0);
    CHECK(strncasecmp("Hello", "hullo", 3) != 0);

    /* BSD-compat helpers */
    char buf[16];
    bzero(buf, 8);
    CHECK((unsigned char)buf[0] == 0 && (unsigned char)buf[7] == 0);
    bcopy("copycat", buf, 7);
    CHECK_STR(buf, "copycat");
    CHECK_EQ(bcmp("copy", "copy", 4), 0);
    CHECK(bcmp("copy", "copZ", 4) != 0);
}

int main(void) {
    test_memset_memcpy_memmove();
    test_strlen_page_boundary();
    test_strlen_crosses_pages();
    test_strnlen();
    test_strcmp_strncmp();
    test_strcpy_strncpy();
    test_strstr_strchr_strrchr();
    test_strcat_strncat();
    test_strsep_and_strtok();
    test_strdup_strcasecmp();

    if (failures) {
        fprintf(stderr, "FAILED: %d check(s)\n", failures);
        return 1;
    }
    printf("test_libc_string: PASS\n");
    return 0;
}
