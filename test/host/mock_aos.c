/* Mocks for aoslib's freestanding environment so the native libc/aos
 * code can be tested on a host Linux box.
 *
 * Contract replicated from the kernel (/tmp/aos-test/kernel/syscall.c,
 * kernel/shm.c):
 *   - SYS_SBRK returns the OLD break pointer (page-aligned) on success
 *     and a negative error code on failure.
 *   - SYS_EXIT / sysprint / thread_yield are no-ops in the tests.
 *   - vfs_open/vfs_stat/vfs_read/vfs_close come from an in-memory
 *     file registry the tests register through vfs_test_register_file().
 */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <sys/mman.h>
#include <stdlib.h>

/* glibc's <unistd.h> declares a different `syscall()` signature and
 * conflicts with the aoslib one, so declare _exit directly. */
extern void _exit(int status) __attribute__((noreturn));

#include <aos/types.h>
#include <aos/syscalls.h>
#include <aos/vfs.h>

/* ------------------------------------------------------------------ */
/* sbrk                                                                 */
/* ------------------------------------------------------------------ */

#define MOCK_HEAP_MAX (128u * 1024u * 1024u)

static uint8_t* g_heap = NULL;
static size_t g_heap_used = 0;

static int heap_ensure(void) {
    if (g_heap) return 1;
    g_heap = mmap(NULL, MOCK_HEAP_MAX, PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return g_heap != MAP_FAILED;
}

void* syscall_sbrk(intptr_t increment) {
    if (!heap_ensure()) return (void*)(int64_t)SYS_RES_KERNEL_ERR;
    if (increment < 0) return (void*)(int64_t)SYS_RES_KERNEL_ERR;
    if ((size_t)increment > (size_t)MOCK_HEAP_MAX - g_heap_used)
        return (void*)(int64_t)SYS_RES_KERNEL_ERR;
    void* old = g_heap + g_heap_used;
    g_heap_used += (size_t)increment;
    return old;
}

/* ------------------------------------------------------------------ */
/* trivial syscalls                                                     */
/* ------------------------------------------------------------------ */

int64_t syscall(uint64_t nr, uint64_t arg1, uint64_t arg2, uint64_t arg3,
                uint64_t arg4, uint64_t arg5) {
    (void)arg1; (void)arg2; (void)arg3; (void)arg4; (void)arg5;
    switch (nr) {
    case SYS_SBRK:
        return (int64_t)syscall_sbrk((int64_t)arg1);
    case SYS_EXIT:
        /* Immediate process exit — glibc's main already calls
         * aoslib's exit(), which lands here. No recursion (unlike
         * calling exit() again). */
        _exit((int)arg1);
        return 0;
    default:
        return 0;
    }
}

void sysprint(const char* str) { (void)str; }
void thread_yield(void) {}
void syssleep(uint64_t ms) { (void)ms; }

/* ------------------------------------------------------------------ */
/* hal                                                                  */
/* ------------------------------------------------------------------ */

void hal_cpu_relax(void) {}

/* ------------------------------------------------------------------ */
/* in-memory vfs registry                                                */
/* ------------------------------------------------------------------ */

typedef struct {
    const char* path;
    const uint8_t* data;
    uint64_t size;
} vfs_test_file_t;

static vfs_test_file_t g_vfs_files[16];
static uint64_t g_vfs_offset[16];
static int g_vfs_count = 0;

/* Register an in-memory file for the duration of a test. Returns the
 * index into the registry, or -1 if the table is full. */
int vfs_test_register_file(const char* path, const uint8_t* data, uint64_t size) {
    if (g_vfs_count >= (int)(sizeof(g_vfs_files) / sizeof(g_vfs_files[0])))
        return -1;
    int idx = g_vfs_count++;
    g_vfs_files[idx].path = path;
    g_vfs_files[idx].data = data;
    g_vfs_files[idx].size = size;
    g_vfs_offset[idx] = 0;
    return idx;
}

void vfs_test_clear(void) { g_vfs_count = 0; }

int vfs_open(const char* path, uint32_t flags) {
    (void)flags;
    for (int i = 0; i < g_vfs_count; i++) {
        if (strcmp(g_vfs_files[i].path, path) == 0) return i + 1;
    }
    return -1;
}

int vfs_close(int fd) {
    if (fd < 1 || fd > g_vfs_count) return -1;
    g_vfs_offset[fd - 1] = 0;
    return 0;
}

int vfs_read(int fd, void* buf, size_t count) {
    if (fd < 1 || fd > g_vfs_count) return -1;
    int idx = fd - 1;
    uint64_t remaining = g_vfs_files[idx].size - g_vfs_offset[idx];
    if (remaining > (uint64_t)count) remaining = (uint64_t)count;
    memcpy(buf, g_vfs_files[idx].data + g_vfs_offset[idx], remaining);
    g_vfs_offset[idx] += remaining;
    return (int)remaining;
}

int vfs_stat(int fd, vfs_stat_info_t* out_stat) {
    if (fd < 1 || fd > g_vfs_count || !out_stat) return -1;
    int idx = fd - 1;
    memset(out_stat, 0, sizeof(*out_stat));
    out_stat->name[0] = '\0';
    out_stat->size_bytes = g_vfs_files[idx].size;
    return 0;
}
