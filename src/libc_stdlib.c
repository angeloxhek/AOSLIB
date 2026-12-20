#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <ctype.h>
#include <limits.h>
#include <string.h>
#include <stdlib.h>
#include <aos/types.h>
#include <aos/syscalls.h>
#include <aos/driver.h>

__attribute__((noreturn)) void exit(int code) {
    syscall(SYS_EXIT, code, 0, 0, 0, 0);
    while (1) {
        hal_cpu_relax();
    }
    unreach();
}

__attribute__((noreturn)) void __stack_chk_fail(void) {
    exit(STAT_STACK_SMASHING);
    unreach();
}

/* Header is exactly 32 bytes so user pointers stay 16-byte aligned
 * (sbrk returns page-aligned memory and all block sizes are
 * multiples of 16). `magic` lets free() reject wild pointers
 * instead of corrupting the heap. */
#define MALLOC_MAGIC 0xA05C4D31u

typedef struct malloc_header {
    size_t size;
    int is_free;
    uint32_t magic;
    struct malloc_header* next;
#if defined(__LP64__) || defined(_WIN64) || defined(__x86_64__) || defined(__aarch64__)
    uint64_t reserved;
#else
    /* 32-bit: pad the tail out to 32 bytes so block payloads stay
     * 16-byte aligned, exactly as on 64-bit. */
    uint32_t reserved1;
    uint32_t reserved2;
    uint64_t reserved3;
#endif
} malloc_header_t;

_Static_assert(sizeof(malloc_header_t) == 32,
               "malloc header must stay 32 bytes for 16-byte alignment");

static malloc_header_t* free_list_start = 0;
static int malloc_initialized = 0;
#define ALIGN_PAGE(x) (((x) + 4095) & ~4095)

/* SYS_SBRK returns the old break on success and a negative error
 * code (SYS_RES_KERNEL_ERR) on failure — not (void*)-1. */
static int sbrk_failed(void* ptr) {
    return ptr == (void*)0 || (intptr_t)ptr < 0;
}

void* malloc(size_t size) {
    if (size == 0) return (void*)0;
    if (size > (size_t)-1 - 15 - sizeof(malloc_header_t) - 4095)
        return (void*)0; /* would overflow the alignment arithmetic */

    size = (size + 15) & ~15;

    if (!malloc_initialized) {
        size_t initial_size = size + sizeof(malloc_header_t);
        initial_size = ALIGN_PAGE(initial_size);

        void* ptr = syscall_sbrk((intptr_t)initial_size);
        if (sbrk_failed(ptr)) return (void*)0;

        free_list_start = (malloc_header_t*)ptr;
        free_list_start->size = initial_size - sizeof(malloc_header_t);
        free_list_start->is_free = 1;
        free_list_start->magic = MALLOC_MAGIC;
        free_list_start->next = (void*)0;
        malloc_initialized = 1;
    }

restart_search:
    
    malloc_header_t* current = free_list_start;
    malloc_header_t* last = (void*)0;
    
    while (current) {
        if (current->is_free && current->size >= size) {
            if (current->size > size + sizeof(malloc_header_t) + 16) {
                malloc_header_t* next_block = (malloc_header_t*)((uint8_t*)current + sizeof(malloc_header_t) + size);
                next_block->size = current->size - size - sizeof(malloc_header_t);
                next_block->is_free = 1;
                next_block->magic = MALLOC_MAGIC;
                next_block->next = current->next;

                current->size = size;
                current->next = next_block;
            }
            current->is_free = 0;
            return (void*)((uint8_t*)current + sizeof(malloc_header_t));
        }
        last = current;
        current = current->next;
    }
    
    size_t total_needed = size + sizeof(malloc_header_t);
    total_needed = ALIGN_PAGE(total_needed);

    malloc_header_t* new_block =
        (malloc_header_t*)syscall_sbrk((intptr_t)total_needed);
    if (sbrk_failed((void*)new_block)) return (void*)0;

    new_block->size = total_needed - sizeof(malloc_header_t);
    new_block->is_free = 1;
    new_block->magic = MALLOC_MAGIC;
    new_block->next = (void*)0;
    
    if (last) {
        last->next = new_block;
    } else {
        free_list_start = new_block;
    }

    goto restart_search;
}

void free(void* ptr) {
    if (!ptr) return;

    malloc_header_t* header = (malloc_header_t*)((uint8_t*)ptr - sizeof(malloc_header_t));
    /* Reject wild/foreign pointers and double frees instead of
     * corrupting the free list. */
    if (header->magic != MALLOC_MAGIC) return;
    if (header->is_free) return;
    header->is_free = 1;
    
    malloc_header_t* current = free_list_start;
    while (current && current->next) {
        if (current->is_free && current->next->is_free) {
            if ((uint8_t*)current + sizeof(malloc_header_t) + current->size == (uint8_t*)current->next) {
                current->size += current->next->size + sizeof(malloc_header_t);
                current->next = current->next->next;
                continue; 
            }
        }
        current = current->next;
    }
}

void* realloc(void* ptr, size_t new_size) {
    if (!ptr) return malloc(new_size);
    if (new_size == 0) {
        free(ptr);
        return 0;
    }
    
    malloc_header_t* header = (malloc_header_t*)((uint8_t*)ptr - sizeof(malloc_header_t));
    if (header->size >= new_size) return ptr;
    
    void* new_ptr = malloc(new_size);
    if (new_ptr) {
        memcpy(new_ptr, ptr, header->size);
        free(ptr);
    }
    return new_ptr;
}

void* calloc(size_t num, size_t size) {
    if (num == 0 || size == 0) {
        return (void*)0;
    }
    size_t max_val = (size_t)-1;
    if (size > max_val / num) {
        return (void*)0;
    }
    size_t total_size = num * size;
    void* ptr = malloc(total_size);
    if (ptr != (void*)0) {
        memset(ptr, 0, total_size);
    }
    return ptr;
}

static inline int char_to_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 255;
}

unsigned long long strtoull(const char *nptr, char **endptr, int base) {
    const char *s = nptr;
    unsigned long long acc = 0;
    int c;
    bool is_neg = false;
    bool overflowed = false;

    while (isspace(*s)) s++;

    if (*s == '-') {
        is_neg = true;
        s++;
    } else if (*s == '+') {
        s++;
    }

    if ((base == 0 || base == 16) && *s == '0' && (*(s + 1) == 'x' || *(s + 1) == 'X')) {
        s += 2;
        base = 16;
    } else if (base == 0) {
        base = (*s == '0') ? 8 : 10;
    }

    if (base < 2 || base > 36) {
        if (endptr) *endptr = (char *)nptr;
        return 0;
    }

    unsigned long long cutoff = ULLONG_MAX / base;
    unsigned int cutlim = ULLONG_MAX % base;

    const char *digits_start = s;
    while (*s) {
        c = char_to_val(*s);
        if (c >= base) break;

        if (overflowed || acc > cutoff || (acc == cutoff && (unsigned int)c > cutlim)) {
            overflowed = true;
        } else {
            acc = acc * base + c;
        }
        s++;
    }

    if (endptr) {
        *endptr = (char *)(s == digits_start ? nptr : s);
    }

    if (overflowed) return ULLONG_MAX;
    return is_neg ? -acc : acc; 
}

long long strtoll(const char *nptr, char **endptr, int base) {
    const char *s = nptr;
    while (isspace(*s)) s++;

    bool is_neg = (*s == '-');
    if (is_neg || *s == '+') s++;

    if (base == 0) {
        if (*s == '0' && (*(s + 1) == 'x' || *(s + 1) == 'X')) {
            s += 2;
            base = 16;
        } else if (*s == '0') {
            base = 8;
        } else {
            base = 10;
        }
    } else if (base == 16 && *s == '0' && (*(s + 1) == 'x' || *(s + 1) == 'X')) {
        s += 2;
    } else if (base < 2 || base > 36) {
        if (endptr) *endptr = (char *)nptr;
        return 0;
    }

    const char *digits_start = s;
    unsigned long long uval = 0;
    bool overflowed = false;
    /* For negative values allow one extra bit (LLONG_MIN). */
    unsigned long long limit =
        is_neg ? ((unsigned long long)LLONG_MAX + 1ULL) : (unsigned long long)LLONG_MAX;

    while (*s) {
        int c_val = char_to_val(*s);
        if (c_val < 0 || c_val == 255 || c_val >= base) break;
        if (uval > (limit - (unsigned long long)c_val) / (unsigned long long)base) {
            overflowed = true;
            break;
        }
        uval = uval * (unsigned long long)base + (unsigned long long)c_val;
        s++;
    }

    if (endptr) *endptr = (char *)(s == digits_start ? nptr : s);

    if (overflowed) return is_neg ? LLONG_MIN : LLONG_MAX;
    if (is_neg) {
        if (uval == ((unsigned long long)LLONG_MAX + 1ULL)) return LLONG_MIN;
        return -(long long)uval;
    }
    return (long long)uval;
}

int atoi(const char *str) {
    return (int)strtoll(str, NULL, 10);
}

long atol(const char *str) {
    return (long)strtoll(str, NULL, 10);
}

long long atoll(const char *str) {
    return (long long)strtoll(str, NULL, 10);
}

static void reverse(char *str, int length) {
    int start = 0;
    int end = length - 1;
    while (start < end) {
        char temp = str[start];
        str[start] = str[end];
        str[end] = temp;
        start++;
        end--;
    }
}

char* ulltoa(unsigned long long value, char* str, int base) {
    if (!str) return (void*)0;
    if (base < 2 || base > 36) {
        *str = '\0';
        return str;
    }

    int i = 0;

    if (value == 0) {
        str[i++] = '0';
        str[i] = '\0';
        return str;
    }

    while (value != 0) {
        unsigned long long rem = value % base;
        str[i++] = (rem > 9) ? (char)((rem - 10) + 'a') : (char)(rem + '0');
        value = value / base;
    }

    str[i] = '\0';

    reverse(str, i);

    return str;
}

char* utoa(unsigned int value, char* str, int base) {
    return ulltoa(value, str, base);
}

char* ultoa(unsigned long value, char* str, int base) {
    return ulltoa(value, str, base);
}

static char* signed_toa(long long value, char* str, int base) {
    if (!str) return (void*)0;
    if (base < 2 || base > 36) {
        *str = '\0';
        return str;
    }
    int i = 0;
    bool isNegative = false;
    unsigned long long uvalue;

    /* Use the absolute value of the magnitude for ANY base
     * (handles LLONG_MIN without overflow). */
    if (value < 0) {
        isNegative = true;
        uvalue = (unsigned long long)(-(value + 1)) + 1ULL;
    } else {
        uvalue = (unsigned long long)value;
    }

    if (uvalue == 0) {
        str[i++] = '0';
        str[i] = '\0';
        return str;
    }

    while (uvalue != 0) {
        unsigned long long rem = uvalue % base;
        str[i++] = (rem > 9) ? (char)((rem - 10) + 'a') : (char)(rem + '0');
        uvalue = uvalue / base;
    }

    if (isNegative) {
        str[i++] = '-';
    }

    str[i] = '\0';
    reverse(str, i);

    return str;
}

char* itoa(int value, char* str, int base) {
    return signed_toa((long long)value, str, base);
}

char* ltoa(long value, char* str, int base) {
    return signed_toa((long long)value, str, base);
}

char* lltoa(long long value, char* str, int base) {
    return signed_toa(value, str, base);
}