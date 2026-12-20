#include <stdint.h>
#include <aos/types.h>
#include <aos/syscalls.h>
#include <aos/process.h>
#include <aos/shm.h>

uint64_t shm_alloc(size_t size_bytes, void** out_vaddr) {
    return (uint64_t)syscall(SYS_SHM_ALLOC, (uint64_t)size_bytes, (uint64_t)out_vaddr, 0, 0, 0);
}

int shm_allow(uint64_t shm_id, apid_t target_pid) {
    return (int)syscall(SYS_SHM_ALLOW, shm_id, (uint64_t)target_pid, 0, 0, 0);
}

void* shm_map(uint64_t shm_id) {
    return (void*)syscall(SYS_SHM_MAP, shm_id, 0, 0, 0, 0);
}

int shm_free(uint64_t shm_id) {
    return (int)syscall(SYS_SHM_FREE, shm_id, 0, 0, 0, 0);
}

aos_shm_desc_t* shm_get_info(uint64_t shm_id) {
    aos_peb_t* peb = AOS_GET_PEB();
    if (!shm_id || !peb->shm_table ||
        peb->shm_table_capacity > AOS_SHM_TABLE_CAPACITY) {
        return (aos_shm_desc_t*)0;
    }
    for (size_t i = 0; i < peb->shm_table_capacity; i++) {
        if (peb->shm_table[i].shm_id == shm_id) return &peb->shm_table[i];
    }
    return (aos_shm_desc_t*)0;
}