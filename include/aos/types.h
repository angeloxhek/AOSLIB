#ifndef AOS_TYPES_H
#define AOS_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
    THREAD_READY,
    THREAD_RUNNING,
    THREAD_BLOCKED,
    THREAD_ZOMBIE
} thread_state_t;

typedef uint32_t apid_t;
typedef uint64_t atid_t;

typedef union {
    struct {
        uint32_t gid;
        uint32_t uid;
    } user;
    uint64_t raw;
} auth_id_t;

typedef enum {
    AOS_SEEK_SET = 0,
    AOS_SEEK_CUR = 1,
    AOS_SEEK_END = 2
} seek_whence_t;

#define SYS_RES_OK                    0
#define SYS_RES_INVALID              -1
#define SYS_RES_NO_PERM              -2
#define SYS_RES_ALREADY              -3
#define SYS_RES_DRV_ERR              -4
#define SYS_RES_QUEUE_EMPTY          -5
#define SYS_RES_DSK_ERR              -6
#define SYS_RES_RANGE                -7
#define SYS_RES_NOTFOUND             -8
#define SYS_RES_OOM                  -9
#define SYS_RES_KERNEL_ERR          -99

#define STAT_OK                       0
#define STAT_STACK_SMASHING        -256
#define STAT_NO_ENTRY              -257
#define STAT_OOM                   -258

#define DRV_ERR_OK                    0
#define DRV_ERR_FOUND              -259
#define DRV_ERR_NOCOMM             -258
#define DRV_ERR_NOTFOUND           -257
#define DRV_ERR_UNKNOWN            -256

typedef struct {
    uint64_t uptime;
    uint64_t boot_time;
    uint64_t frequency;
} time_info_t;

typedef enum __attribute__((packed)) {
    STARTUP_MAIN = 1,
    STARTUP_DRIVERMAIN
} startup_type_t;
#if defined(__cplusplus)
static_assert(sizeof(startup_type_t) == 1, "startup_type_t ABI must remain 1 byte");
#else
_Static_assert(sizeof(startup_type_t) == 1, "startup_type_t ABI must remain 1 byte");
#endif
typedef struct {
    startup_type_t type;
    thread_state_t state;
    union {
        struct {
            int argc;
            int envc;
            char** argv;
            char** envp;
        } main;
        struct {
            void* reserved1;
            void* reserved2;
        } driver;
    } data;
} startup_info_t;

typedef struct {
    const char* name;
    uint8_t* data;
    uint64_t size;
    startup_info_t* info;
    uint64_t arg_val;
} spawn_args_t;

#ifndef UNUSED
    #define UNUSED(x) (void)(x)
#endif
#ifndef likely
    #define likely(x)   __builtin_expect(!!(x), 1)
#endif
#ifndef unlikely
    #define unlikely(x) __builtin_expect(!!(x), 0)
#endif
#ifndef unreach
    #define unreach __builtin_unreachable
#endif
#ifndef MIN
    #define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef MAX
    #define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef CLAMP
    #define CLAMP(v, min_v, max_v) (MAX((min_v), MIN((v), (max_v))))
#endif
#if defined(__x86_64__) || defined(__i386__) || defined(__aarch64__) || defined(__ARM_FEATURE_UNALIGNED)
    #define FAST_UNALIGNED_ACCESS 1
#else
    #define FAST_UNALIGNED_ACCESS 0
#endif
typedef uintptr_t __attribute__((__may_alias__, __aligned__(1))) unaligned_word_t;
typedef uintptr_t __attribute__((__may_alias__)) aligned_word_t;

#if UINTPTR_MAX == 0xFFFFFFFFFFFFFFFFULL
    #define ONES_MASK  0x0101010101010101ULL
    #define HIGHS_MASK 0x8080808080808080ULL
#else
    #define ONES_MASK  0x01010101U
    #define HIGHS_MASK 0x80808080U
#endif
#define HAS_ZERO_BYTE(w) (((w) - ONES_MASK) & ~(w) & HIGHS_MASK)

#define SAFE_WORD_READ(ptr) (((uintptr_t)(ptr) & 0xFFF) <= (0x1000 - sizeof(uintptr_t)))

#ifdef __cplusplus
}
#endif
#endif /* AOS_TYPES_H */