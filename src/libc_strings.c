#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <aos/types.h>

int strcasecmp(const char* s1, const char* s2) {
    if (s1 == s2) return 0;
    const uint8_t* a8 = (const uint8_t*)s1;
    const uint8_t* b8 = (const uint8_t*)s2;
    for (;;) {
        int32_t c1 = tolower((int)*a8);
        int32_t c2 = tolower((int)*b8);
        if (c1 != c2) return c1 - c2;
        if (c1 == '\0') return 0;
        a8++; b8++;
    }
}

int strncasecmp(const char* s1, const char* s2, size_t n) {
    if (s1 == s2 || n == 0) return 0;
    const uint8_t* a8 = (const uint8_t*)s1;
    const uint8_t* b8 = (const uint8_t*)s2;
    while (n > 0) {
        int32_t c1 = tolower((int)*a8);
        int32_t c2 = tolower((int)*b8);
        if (c1 != c2) return c1 - c2;
        if (c1 == '\0') return 0;
        a8++; b8++; n--;
    }
    return 0;
}

void bzero(void *s, size_t n) {
    memset(s, 0, n);
}

void bcopy(const void *src, void *dest, size_t n) {
    memmove(dest, src, n);
}

int bcmp(const void *s1, const void *s2, size_t n) {
    return memcmp(s1, s2, n);
}