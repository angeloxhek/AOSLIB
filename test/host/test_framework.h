/* Minimal self-contained framework for the aoslib host test suite.
 *
 * Each test file:
 *   #include "test_framework.h"   (before any aoslib code)
 *   static int failures = 0;
 *   static int run_tests(void) { CHECK(...); return failures; }
 *   int main(void) {
 *       int f = run_tests();
 *       printf("%s\n", f ? "FAIL" : "PASS");
 *       return f;
 *   }
 *
 * CHECK macro is anonymous-scope friendly and prints the file/line
 * and the failing expression to stderr.
 */
#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond) do { \
    if (!(cond)) { \
        failures++; \
        fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    } \
} while (0)

#define CHECK_EQ(a, b) do { \
    long long _a = (long long)(a), _b = (long long)(b); \
    if (_a != _b) { \
        failures++; \
        fprintf(stderr, "  FAIL %s:%d: %s (=%lld) != %s (=%lld)\n", \
                __FILE__, __LINE__, #a, _a, #b, _b); \
    } \
} while (0)

#define CHECK_STR(a, b) do { \
    if (strcmp((a), (b)) != 0) { \
        failures++; \
        fprintf(stderr, "  FAIL %s:%d: %s (\"%s\") != %s (\"%s\")\n", \
                __FILE__, __LINE__, #a, (a), #b, (b)); \
    } \
} while (0)

#endif /* TEST_FRAMEWORK_H */
