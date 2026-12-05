#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <aos/types.h>

int strcasecmp(const char* s1, const char* s2) {
    if (s1 == s2) return 0;
    const uint8_t* a8 = (const uint8_t*)s1;
    const uint8_t* b8 = (const uint8_t*)s2;
    while (((uintptr_t)a8 & (sizeof(uintptr_t) - 1)) != 0) {
        int32_t c1 = tolower(*a8);
        int32_t c2 = tolower(*b8);
        if (c1 != c2 || c1 == '\0') return c1 - c2;
        a8++; b8++;
    }
#if FAST_UNALIGNED_ACCESS
    while (SAFE_WORD_READ(b8)) {
        uintptr_t w1 = *(const aligned_word_t*)a8;
        uintptr_t w2 = *(const unaligned_word_t*)b8;
        if (w1 != w2 || HAS_ZERO_BYTE(w1)) break;
        a8 += sizeof(uintptr_t);
        b8 += sizeof(uintptr_t);
    }
#else
    if (((uintptr_t)b8 & (sizeof(uintptr_t) - 1)) == 0) {
        const aligned_word_t* a_word = (const aligned_word_t*)a8;
        const aligned_word_t* b_word = (const aligned_word_t*)b8;
        while (1) {
            uintptr_t w1 = *a_word;
            uintptr_t w2 = *b_word;
            if (w1 != w2 || HAS_ZERO_BYTE(w1)) break;
            a_word++; b_word++;
        }
        a8 = (const uint8_t*)a_word;
        b8 = (const uint8_t*)b_word;
    }
#endif
    while (1) {
        int32_t c1 = tolower(*a8);
        int32_t c2 = tolower(*b8);
        if (c1 != c2 || c1 == '\0') return c1 - c2;
        a8++; b8++;
    }
}

int strncasecmp(const char* s1, const char* s2, size_t n) {
    if (s1 == s2 || n == 0) return 0;
    const uint8_t* a8 = (const uint8_t*)s1;
    const uint8_t* b8 = (const uint8_t*)s2;
    while (n > 0 && ((uintptr_t)a8 & (sizeof(uintptr_t) - 1)) != 0) {
        int32_t c1 = tolower(*a8);
        int32_t c2 = tolower(*b8);
        if (c1 != c2 || c1 == '\0') return c1 - c2;
        a8++; b8++; n--;
    }
    if (n == 0) return 0;
#if FAST_UNALIGNED_ACCESS
    while (n >= sizeof(uintptr_t) && SAFE_WORD_READ(b8)) {
        uintptr_t w1 = *(const aligned_word_t*)a8;
        uintptr_t w2 = *(const unaligned_word_t*)b8;
        if (w1 != w2 || HAS_ZERO_BYTE(w1)) break;
        a8 += sizeof(uintptr_t);
        b8 += sizeof(uintptr_t);
        n -= sizeof(uintptr_t);
    }
#else
    if (((uintptr_t)b8 & (sizeof(uintptr_t) - 1)) == 0) {
        const aligned_word_t* a_word = (const aligned_word_t*)a8;
        const aligned_word_t* b_word = (const aligned_word_t*)b8;
        while (n >= sizeof(uintptr_t)) {
            uintptr_t w1 = *a_word;
            uintptr_t w2 = *b_word;
            if (w1 != w2 || HAS_ZERO_BYTE(w1)) break;
            a_word++;
            b_word++;
            n -= sizeof(uintptr_t);
        }
        a8 = (const uint8_t*)a_word;
        b8 = (const uint8_t*)b_word;
    }
#endif
    while (n--) {
        int32_t c1 = tolower(*a8);
        int32_t c2 = tolower(*b8);
        if (c1 != c2 || c1 == '\0') return c1 - c2;
        a8++; b8++;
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