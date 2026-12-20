#ifndef AOS_SHM_H
#define AOS_SHM_H

#include <stdint.h>
#include <aos/types.h>

#ifdef __cplusplus
extern "C" {
#endif
#define AOS_SHM_TABLE_CAPACITY 128

typedef struct aos_shm_desc {
    uint64_t shm_id;
    uint64_t size;
    uint64_t vaddr;
    uint32_t flags;
    uint32_t active;
} aos_shm_desc_t;

#ifndef AOSKERNEL
uint64_t shm_alloc(uint64_t size_bytes, void** out_vaddr);
int shm_allow(uint64_t shm_id, apid_t target_pid);
void* shm_map(uint64_t shm_id);
int shm_free(uint64_t shm_id);
aos_shm_desc_t* shm_get_info(uint64_t shm_id);
#endif
#ifdef __cplusplus
}
#endif
#endif /* AOS_SHM_H */
