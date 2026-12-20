#ifndef AOS_SHM_H
#define AOS_SHM_H

#include <stdint.h>
#include <stddef.h>
#include <aos/types.h>

#ifdef __cplusplus
extern "C" {
#endif
#define AOS_SHM_TABLE_CAPACITY 128

typedef struct aos_shm_desc {
    uint64_t shm_id;
    size_t   size;
    uintptr_t vaddr;
    uint32_t flags;
    uint32_t active;
} aos_shm_desc_t;

/* On 64-bit targets the descriptor stays 32 bytes: 8-byte ids,
 * 8-byte size, 8-byte vaddr, two 4-byte words. Asserted here so the
 * kernel's own _Static_assert in kernel/shm.c agrees. */
#if defined(__LP64__) || defined(_WIN64) || defined(__x86_64__) || defined(__aarch64__)
#if defined(__cplusplus)
    static_assert(sizeof(aos_shm_desc_t) == 32,
                  "aos_shm_desc_t ABI must remain 32 bytes on 64-bit");
#else
    _Static_assert(sizeof(aos_shm_desc_t) == 32,
                   "aos_shm_desc_t ABI must remain 32 bytes on 64-bit");
#endif
#endif

#ifndef AOSKERNEL
uint64_t shm_alloc(size_t size_bytes, void** out_vaddr);
int shm_allow(uint64_t shm_id, apid_t target_pid);
void* shm_map(uint64_t shm_id);
int shm_free(uint64_t shm_id);
aos_shm_desc_t* shm_get_info(uint64_t shm_id);
#endif
#ifdef __cplusplus
}
#endif
#endif /* AOS_SHM_H */
