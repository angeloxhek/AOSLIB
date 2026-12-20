#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <aos/types.h>

void* memset(void* ptr, int value, size_t n) {
    uint8_t* p8 = (uint8_t*)ptr;
    uint8_t byte_val = (uint8_t)value;
    if (n < sizeof(uintptr_t) * 2) {
        while (n--) *p8++ = byte_val;
        return ptr;
    }
    while (((uintptr_t)p8 & (sizeof(uintptr_t) - 1)) != 0) {
        *p8++ = byte_val;
        n--;
    }
    uintptr_t pattern = byte_val;
    pattern |= pattern << 8;
#if UINTPTR_MAX >= 0xFFFFFFFFU
    pattern |= pattern << 16;
#endif
#if UINTPTR_MAX >= 0xFFFFFFFFFFFFFFFFULL
    pattern |= pattern << 32;
#endif
    aligned_word_t* p_word = (aligned_word_t*)p8;
    size_t words = n / sizeof(uintptr_t);
    size_t unrolled = words >> 3;
    while (unrolled--) {
        p_word[0] = pattern; p_word[1] = pattern;
        p_word[2] = pattern; p_word[3] = pattern;
        p_word[4] = pattern; p_word[5] = pattern;
        p_word[6] = pattern; p_word[7] = pattern;
        p_word += 8;
    }
    size_t rem_words = words & 7;
    while (rem_words--) *p_word++ = pattern;
    p8 = (uint8_t*)p_word;
    size_t rem_bytes = n & (sizeof(uintptr_t) - 1);
    while (rem_bytes--) *p8++ = byte_val;
    return ptr;
}

void* memcpy(void* dest, const void* src, size_t n) {
    uint8_t* d8 = (uint8_t*)dest;
    const uint8_t* s8 = (const uint8_t*)src;
    if (n < sizeof(uintptr_t) * 2) {
        while (n--) *d8++ = *s8++;
        return dest;
    }
    while (((uintptr_t)d8 & (sizeof(uintptr_t) - 1)) != 0) {
        *d8++ = *s8++;
        n--;
    }
#if FAST_UNALIGNED_ACCESS
    aligned_word_t* d_word = (aligned_word_t*)d8;
    const unaligned_word_t* s_word = (const unaligned_word_t*)s8;
    size_t words = n / sizeof(uintptr_t);
    size_t unrolled = words >> 3;
    while (unrolled--) {
        d_word[0] = s_word[0]; d_word[1] = s_word[1];
        d_word[2] = s_word[2]; d_word[3] = s_word[3];
        d_word[4] = s_word[4]; d_word[5] = s_word[5];
        d_word[6] = s_word[6]; d_word[7] = s_word[7];
        d_word += 8; s_word += 8;
    }
    size_t rem_words = words & 7;
    while (rem_words--) *d_word++ = *s_word++;
    d8 = (uint8_t*)d_word;
    s8 = (const uint8_t*)s_word;
    n &= (sizeof(uintptr_t) - 1);
#else
    if (((uintptr_t)s8 & (sizeof(uintptr_t) - 1)) == 0) {
        aligned_word_t* d_word = (aligned_word_t*)d8;
        const aligned_word_t* s_word = (const aligned_word_t*)s8;
        size_t words = n / sizeof(uintptr_t);
        size_t unrolled = words >> 3;
        while (unrolled--) {
            d_word[0] = s_word[0]; d_word[1] = s_word[1];
            d_word[2] = s_word[2]; d_word[3] = s_word[3];
            d_word[4] = s_word[4]; d_word[5] = s_word[5];
            d_word[6] = s_word[6]; d_word[7] = s_word[7];
            d_word += 8; s_word += 8;
        }
        size_t rem_words = words & 7;
        while (rem_words--) *d_word++ = *s_word++;
        d8 = (uint8_t*)d_word;
        s8 = (const uint8_t*)s_word;
        n &= (sizeof(uintptr_t) - 1);
    } else {
        size_t unrolled_bytes = n >> 3;
        while (unrolled_bytes--) {
            d8[0] = s8[0]; d8[1] = s8[1]; d8[2] = s8[2]; d8[3] = s8[3];
            d8[4] = s8[4]; d8[5] = s8[5]; d8[6] = s8[6]; d8[7] = s8[7];
            d8 += 8; s8 += 8;
        }
        n &= 7;
    }
#endif
    while (n--) *d8++ = *s8++;
    return dest;
}

void* memmove(void* dest, const void* src, size_t n) {
    uint8_t* d8 = (uint8_t*)dest;
    const uint8_t* s8 = (const uint8_t*)src;
    if (unlikely(d8 == s8 || n == 0)) return dest;
    if (d8 < s8 || (uintptr_t)(d8 - s8) >= n) return memcpy(dest, src, n);
    d8 += n; s8 += n;
    if (n < sizeof(uintptr_t) * 2) {
        while (n--) *--d8 = *--s8;
        return dest;
    }
    while (((uintptr_t)d8 & (sizeof(uintptr_t) - 1)) != 0) {
        *--d8 = *--s8;
        n--;
    }
#if FAST_UNALIGNED_ACCESS
    aligned_word_t* d_word = (aligned_word_t*)d8;
    const unaligned_word_t* s_word = (const unaligned_word_t*)s8;
    size_t words = n / sizeof(uintptr_t);
    size_t unrolled = words >> 3;
    while (unrolled--) {
        d_word -= 8; s_word -= 8;
        d_word[7] = s_word[7]; d_word[6] = s_word[6];
        d_word[5] = s_word[5]; d_word[4] = s_word[4];
        d_word[3] = s_word[3]; d_word[2] = s_word[2];
        d_word[1] = s_word[1]; d_word[0] = s_word[0];
    }
    size_t rem_words = words & 7;
    while (rem_words--) *--d_word = *--s_word;
    d8 = (uint8_t*)d_word;
    s8 = (const uint8_t*)s_word;
    n &= (sizeof(uintptr_t) - 1);
#else
    if (((uintptr_t)s8 & (sizeof(uintptr_t) - 1)) == 0) {
        aligned_word_t* d_word = (aligned_word_t*)d8;
        const aligned_word_t* s_word = (const aligned_word_t*)s8;
        size_t words = n / sizeof(uintptr_t);
        size_t unrolled = words >> 3;
        while (unrolled--) {
            d_word -= 8; s_word -= 8;
            d_word[7] = s_word[7]; d_word[6] = s_word[6];
            d_word[5] = s_word[5]; d_word[4] = s_word[4];
            d_word[3] = s_word[3]; d_word[2] = s_word[2];
            d_word[1] = s_word[1]; d_word[0] = s_word[0];
        }
        size_t rem_words = words & 7;
        while (rem_words--) *--d_word = *--s_word;
        d8 = (uint8_t*)d_word;
        s8 = (const uint8_t*)s_word;
        n &= (sizeof(uintptr_t) - 1);
    } else {
        size_t unrolled_bytes = n >> 3;
        while (unrolled_bytes--) {
            d8 -= 8; s8 -= 8;
            d8[7] = s8[7]; d8[6] = s8[6]; d8[5] = s8[5]; d8[4] = s8[4];
            d8[3] = s8[3]; d8[2] = s8[2]; d8[1] = s8[1]; d8[0] = s8[0];
        }
        n &= 7;
    }
#endif
    while (n--) *--d8 = *--s8;
    return dest;
}

int memcmp(const void* s1, const void* s2, size_t n) {
    const uint8_t* a8 = (const uint8_t*)s1;
    const uint8_t* b8 = (const uint8_t*)s2;
    if (unlikely(a8 == b8 || n == 0)) return 0;
    if (n < sizeof(uintptr_t) * 2) {
        while (n--) {
            if (*a8 != *b8) return (int)*a8 - (int)*b8;
            a8++; b8++;
        }
        return 0;
    }
    while (((uintptr_t)a8 & (sizeof(uintptr_t) - 1)) != 0) {
        if (*a8 != *b8) return (int)*a8 - (int)*b8;
        a8++; b8++; n--;
    }
#if FAST_UNALIGNED_ACCESS
    const aligned_word_t* a_word = (const aligned_word_t*)a8;
    const unaligned_word_t* b_word = (const unaligned_word_t*)b8;
    size_t words = n / sizeof(uintptr_t);
    size_t unrolled = words >> 3;
    while (unrolled--) {
        if (a_word[0] != b_word[0] || a_word[1] != b_word[1] ||
            a_word[2] != b_word[2] || a_word[3] != b_word[3] ||
            a_word[4] != b_word[4] || a_word[5] != b_word[5] ||
            a_word[6] != b_word[6] || a_word[7] != b_word[7]) {
            a8 = (const uint8_t*)a_word;
            b8 = (const uint8_t*)b_word;
            size_t check = sizeof(uintptr_t) * 8;
            while (check--) {
                if (*a8 != *b8) return (int)*a8 - (int)*b8;
                a8++; b8++;
            }
        }
        a_word += 8;
        b_word += 8;
    }
    size_t rem_words = words & 7;
    while (rem_words--) {
        if (*a_word != *b_word) {
            a8 = (const uint8_t*)a_word;
            b8 = (const uint8_t*)b_word;
            size_t check = sizeof(uintptr_t);
            while (check--) {
                if (*a8 != *b8) return (int)*a8 - (int)*b8;
                a8++; b8++;
            }
        }
        a_word++; b_word++;
    }
    a8 = (const uint8_t*)a_word;
    b8 = (const uint8_t*)b_word;
    n &= (sizeof(uintptr_t) - 1);
#else
    if (((uintptr_t)b8 & (sizeof(uintptr_t) - 1)) == 0) {
        const aligned_word_t* a_word = (const aligned_word_t*)a8;
        const aligned_word_t* b_word = (const aligned_word_t*)b8;
        size_t words = n / sizeof(uintptr_t);
        size_t unrolled = words >> 3;
        while (unrolled--) {
            if (a_word[0] != b_word[0] || a_word[1] != b_word[1] ||
                a_word[2] != b_word[2] || a_word[3] != b_word[3] ||
                a_word[4] != b_word[4] || a_word[5] != b_word[5] ||
                a_word[6] != b_word[6] || a_word[7] != b_word[7]) {
                a8 = (const uint8_t*)a_word;
                b8 = (const uint8_t*)b_word;
                size_t check = sizeof(uintptr_t) * 8;
                while (check--) {
                    if (*a8 != *b8) return (int)*a8 - (int)*b8;
                    a8++; b8++;
                }
            }
            a_word += 8; b_word += 8;
        }
        size_t rem_words = words & 7;
        while (rem_words--) {
            if (*a_word != *b_word) {
                a8 = (const uint8_t*)a_word;
                b8 = (const uint8_t*)b_word;
                size_t check = sizeof(uintptr_t);
                while (check--) {
                    if (*a8 != *b8) return (int)*a8 - (int)*b8;
                    a8++; b8++;
                }
            }
            a_word++; b_word++;
        }
        a8 = (const uint8_t*)a_word;
        b8 = (const uint8_t*)b_word;
        n &= (sizeof(uintptr_t) - 1);
    } else {
		size_t unrolled_bytes = n >> 3;
		while (unrolled_bytes--) {
			if (a8[0] != b8[0]) return (int)a8[0] - (int)b8[0];
			if (a8[1] != b8[1]) return (int)a8[1] - (int)b8[1];
			if (a8[2] != b8[2]) return (int)a8[2] - (int)b8[2];
			if (a8[3] != b8[3]) return (int)a8[3] - (int)b8[3];
			if (a8[4] != b8[4]) return (int)a8[4] - (int)b8[4];
			if (a8[5] != b8[5]) return (int)a8[5] - (int)b8[5];
			if (a8[6] != b8[6]) return (int)a8[6] - (int)b8[6];
			if (a8[7] != b8[7]) return (int)a8[7] - (int)b8[7];
			a8 += 8; b8 += 8;
		}
		n &= 7;
	}
#endif
	while (n--) {
		if (*a8 != *b8) return (int)*a8 - (int)*b8;
		a8++; b8++;
	}
	return 0;
}

int strcmp(const char* s1, const char* s2) {
    if (unlikely(s1 == s2)) return 0;
    const uint8_t* a8 = (const uint8_t*)s1;
    const uint8_t* b8 = (const uint8_t*)s2;
    for (;;) {
        uint8_t a = *a8;
        uint8_t b = *b8;
        if (a != b) return (int)a - (int)b;
        if (a == '\0') return 0;
        a8++; b8++;
    }
}

int strncmp(const char* s1, const char* s2, size_t n) {
    if (unlikely(s1 == s2 || n == 0)) return 0;
    const uint8_t* a8 = (const uint8_t*)s1;
    const uint8_t* b8 = (const uint8_t*)s2;
    while (n > 0) {
        uint8_t a = *a8;
        uint8_t b = *b8;
        if (a != b) return (int)a - (int)b;
        if (a == '\0') return 0;
        a8++; b8++; n--;
    }
    return 0;
}

char* strcpy(char* dest, const char* src) {
    char* d = dest;
    for (;;) {
        uint8_t c = (uint8_t)*src++;
        *d++ = (char)c;
        if (c == '\0') return dest;
    }
}

char* strncpy(char* dest, const char* src, size_t n) {
    if (n == 0) return dest;
    size_t i = 0;
    for (; i < n; i++) {
        uint8_t c = (uint8_t)src[i];
        dest[i] = (char)c;
        if (c == '\0') break;
    }
    /* Zero-pad the remainder (possibly none) */
    while (i < n) { dest[i] = '\0'; i++; }
    return dest;
}

size_t strlcpy(char* dest, const char* src, size_t size) {
    if (unlikely(src == (void*)0)) {
        if (size > 0 && dest != (void*)0) dest[0] = '\0';
        return 0;
    }
    if (unlikely(dest == (void*)0)) return 0;
    size_t src_len = strlen(src);
    if (size != 0) {
        size_t copy_len = (src_len >= size) ? (size - 1) : src_len;
        if (copy_len > 0) memcpy(dest, src, copy_len);
        dest[copy_len] = '\0';
    }
    return src_len;
}

char* strdup(const char* s) {
    if (s == (void*)0) {
        return (void*)0;
    }
    size_t len = strlen(s);
    char* copy = (char*)malloc(len + 1);
    if (copy == (void*)0) {
        return (void*)0;
    }
    memcpy(copy, s, len + 1);
    return copy;
}

char* strchr(const char* s, int c) {
    while (*s != (char)c) {
        if (*s == '\0') {
            return (void*)0;
        }
        s++;
    }
    return (char*)s;
}

char* strrchr(const char* s, int c) {
    const char* last_occurrence = (void*)0;
    do {
        if (*s == (char)c) {
            last_occurrence = s;
        }
    } while (*s++);
    return (char*)last_occurrence;
}

size_t strlen(const char* s) {
    const char* p = s;
    while (*p != '\0') p++;
    return (size_t)(p - s);
}

size_t strnlen(const char* s, size_t maxlen) {
    if (maxlen == 0) return 0;
    const char* p = s;
    while (maxlen > 0 && *p != '\0') { p++; maxlen--; }
    return (size_t)(p - s);
}

char* strcat(char* dest, const char* src) {
    char* d = dest;
    while (*d != '\0') {
        d++;
    }
    while (*src != '\0') {
        *d = *src;
        d++;
        src++;
    }
    *d = '\0';
    return dest;
}

char* strncat(char* dest, const char* src, size_t n) {
    char* d = dest;
    while (*d != '\0') {
        d++;
    }
    while (n > 0 && *src != '\0') {
        *d = *src;
        d++;
        src++;
        n--;
    }
    *d = '\0';
    return dest;
}

size_t strlcat(char* dest, const char* src, size_t size) {
    size_t dest_len = 0;
    size_t src_len = 0;
    while (src[src_len] != '\0') {
        src_len++;
    }
    while (dest_len < size && dest[dest_len] != '\0') {
        dest_len++;
    }
    if (dest_len == size) {
        return size + src_len;
    }
    size_t copy_len;
    if (src_len < (size - dest_len - 1)) {
        copy_len = src_len;
    } else {
        copy_len = size - dest_len - 1;
    }
    for (size_t i = 0; i < copy_len; i++) {
        dest[dest_len + i] = src[i];
    }
    dest[dest_len + copy_len] = '\0';
    return dest_len + src_len;
}

static int is_delim(char c, const char* delim) {
    if (delim == (void*)0) {
        return 0;
    }
    
    while (*delim != '\0') {
        if (c == *delim) {
            return 1;
        }
        delim++;
    }
    return 0;
}

char* strtok_r(char* str, const char* delim, char** saveptr) {
    char* token;

    if (str == (void*)0) {
        str = *saveptr;
    }

    if (str == (void*)0) {
        return (void*)0;
    }

    while (*str != '\0' && is_delim(*str, delim)) {
        str++;
    }

    if (*str == '\0') {
        *saveptr = str;
        return (void*)0;
    }
	
    token = str;

    while (*str != '\0' && !is_delim(*str, delim)) {
        str++;
    }
	
    if (*str != '\0') {
        *str = '\0';
        *saveptr = str + 1;
    } else {
        *saveptr = str;
    }

    return token;
}

static __thread char* tls_saveptr = (void*)0;
char* strtok(char* str, const char* delim) {
    return strtok_r(str, delim, &tls_saveptr);
}

char* strsep(char** stringp, const char* delim) {
    if (stringp == (void*)0) {
        return (void*)0;
    }

    char* begin = *stringp;
    char* end;
    
    if (begin == (void*)0) {
        return (void*)0;
    }
    
    end = begin;
    while (*end != '\0' && !is_delim(*end, delim)) {
        end++;
    }
    
    if (*end != '\0') {
        *end = '\0';
        *stringp = end + 1;
    } else {
        *stringp = (void*)0;
    }

    return begin;
}

char* strstr(const char* haystack, const char* needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0) {
        return (char*)haystack;
    }
    /* Jump between candidate positions with strchr() on the first
     * byte instead of comparing at every offset (O(n*m) -> ~O(n)). */
    const char* candidate = haystack;
    while ((candidate = strchr(candidate, needle[0])) != NULL) {
        size_t i = 1;
        while (i < nlen && candidate[i] == needle[i]) i++;
        if (i == nlen) {
            return (char*)candidate;
        }
        candidate++;
    }
    return (void*)0;
}