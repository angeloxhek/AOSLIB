/* Tests for the freestanding string-compat layer (src/libc_strings.c)
 * and ctype (src/libc_ctype.c). */
#include "test_framework.h"

#include <ctype.h>
#include <string.h>

/* strcasecmp/strncasecmp and ctype under test */

static int failures = 0;

int main(void) {
    /* --- strcasecmp/strncasecmp --- */
    CHECK_EQ(strcasecmp("Hello", "hello"), 0);
    CHECK_EQ(strcasecmp("ABC", "abc"), 0);
    CHECK(strcasecmp("Hello", "hellp") != 0);
    CHECK(strcasecmp("", "") == 0);
    CHECK(strcasecmp("abc", "abcd") != 0);
    CHECK(strcasecmp("abc", "abd") < 0);

    CHECK_EQ(strncasecmp("Hello", "hello", 10), 0);
    CHECK_EQ(strncasecmp("Hello", "hello", 0), 0);
    CHECK_EQ(strncasecmp("abc", "abc", 2), 0);
    CHECK(strncasecmp("abcd", "abce", 2) == 0);   /* capped at 2: equal prefix */
    CHECK(strncasecmp("abce", "abcf", 4) < 0);
    CHECK(strncasecmp("hello", "HELLO", 3) == 0);

    /* --- ctype --- */
    CHECK(isdigit('0') && isdigit('9'));
    CHECK(!isdigit('a') && !isdigit('-'));
    CHECK(!isdigit(-1));   /* EOF must not match */
    CHECK(!isdigit(256));

    CHECK(isalpha('a') && isalpha('z') && isalpha('A') && isalpha('Z'));
    CHECK(!isalpha('0'));

    CHECK(isalnum('a') && isalnum('0') && !isalnum('-'));
    CHECK(isxdigit('f') && isxdigit('F') && isxdigit('A') && isxdigit('9'));
    CHECK(!isxdigit('g'));

    CHECK(isspace(' ') && isspace('\t') && isspace('\n') && isspace('\r') &&
          isspace('\v') && isspace('\f'));
    CHECK(!isspace('x'));

    CHECK(isprint(' ') && isprint('~'));
    CHECK(!isprint('\n') && !isprint('\x7F') && !isprint(-1));

    CHECK(iscntrl('\0') && iscntrl('\x1F') && iscntrl(0x7F));
    CHECK(!iscntrl(' '));

    CHECK(ispunct('!') && ispunct('?') && ispunct('.') && !ispunct(' ') &&
          !ispunct('a') && !ispunct('0'));

    CHECK_EQ(tolower('A'), 'a');
    CHECK_EQ(tolower('z'), 'z');
    CHECK_EQ(tolower('-'), '-');
    CHECK_EQ(tolower(-1), -1);   /* EOF is returned unchanged */

    CHECK_EQ(toupper('a'), 'A');
    CHECK_EQ(toupper('Z'), 'Z');
    CHECK_EQ(toupper('-'), '-');
    CHECK_EQ(toupper(-1), -1);

    if (failures) {
        fprintf(stderr, "FAILED: %d check(s)\n", failures);
        return 1;
    }
    printf("test_libc_ctype: PASS\n");
    return 0;
}
