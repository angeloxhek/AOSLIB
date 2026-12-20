/*
 * aos_rpc.h — internal IPC/SHM RPC helpers shared by the driver client
 * modules (auth, vfs, video, window, pci, input).
 *
 * This header is private to aoslib: it is not installed as a public
 * aos API header and must never introduce POSIX/C-standard names
 * (open/read/write/...). All helpers keep the native aos_* naming
 * so the POSIX compatibility layer (aosliblin) stays intact.
 *
 * Guarantees provided here:
 *  - driver PIDs are validated (pid 0 or negative-cast values are
 *    rejected with DRV_ERR_NOCOMM instead of being sent to the kernel);
 *  - every request/response message_t is zeroed before use;
 *  - ipc_send() failures are propagated instead of blocking forever
 *    in ipc_recv_ex() waiting for a reply that will never arrive;
 *  - SHM regions are allocated *and* shared with the driver in one
 *    step, with shm_free() on every error path (no leaks).
 */
#ifndef AOS_RPC_H
#define AOS_RPC_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include <aos/types.h>
#include <aos/driver.h>
#include <aos/ipc.h>
#include <aos/shm.h>

/* A cached driver PID is usable only when it is a small positive
 * value. The kernel reports "driver not registered" as 0, and any
 * negative syscall error cast to apid_t (uint32_t) shows up as a
 * huge value with the sign bit set. Both must be rejected. */
static inline int aos_rpc_pid_valid(apid_t pid) {
    return pid != 0 && (int32_t)pid > 0;
}

/*
 * Resolve (and cache) the PID of a driver.
 * Returns DRV_ERR_OK on success, DRV_ERR_NOCOMM when the driver is
 * not registered yet. Never stores an invalid PID.
 */
static inline int aos_rpc_ensure_pid(apid_t *pid, driver_type_t type) {
    if (!pid) return DRV_ERR_NOCOMM;
    if (!aos_rpc_pid_valid(*pid)) {
        apid_t fresh = get_driver_pid(type);
        if (!aos_rpc_pid_valid(fresh)) return DRV_ERR_NOCOMM;
        *pid = fresh;
    }
    return DRV_ERR_OK;
}

/*
 * Synchronous request/response RPC against a driver.
 * `req` must already be zero-initialised by the caller (all fields
 * except type/subtype/params/data are set here); `resp` is zeroed
 * internally. Returns the driver's status code (resp->param1) or a
 * negative ipc_send() error. Never blocks when the send failed.
 */
static inline int aos_rpc_call(apid_t pid, msg_type_t type,
                               message_t *req, message_t *resp) {
    if (!aos_rpc_pid_valid(pid)) return DRV_ERR_NOCOMM;
    if (!req || !resp) return SYS_RES_INVALID;

    memset(resp, 0, sizeof(*resp));
    req->type = type;

    int64_t id = ipc_send(pid, req);
    if (id < 0) return (int)id;

    ipc_recv_ex(pid, type, MSG_SUBTYPE_NONE, (uint64_t)id,
                MSG_FLAG_NONE, resp);
    return (int)resp->param1;
}

/*
 * Allocate a SHM region and share it with `pid` in one step.
 * Returns the SHM id (non-zero) and stores the local mapping in
 * *out_vaddr, or returns 0 on any failure (invalid pid, size 0,
 * shm_alloc/shm_allow failure) without leaking the region.
 */
static inline uint64_t aos_rpc_shm_alloc(size_t size, apid_t pid,
                                         void **out_vaddr) {
    if (!out_vaddr) return 0;
    *out_vaddr = NULL;
    if (size == 0) return 0;
    if (!aos_rpc_pid_valid(pid)) return 0;

    void *vaddr = NULL;
    uint64_t shm_id = shm_alloc((uint64_t)size, &vaddr);
    if (shm_id == 0 || vaddr == NULL) return 0;

    if (shm_allow(shm_id, pid) != SYS_RES_OK) {
        shm_free(shm_id);
        return 0;
    }

    *out_vaddr = vaddr;
    return shm_id;
}

#endif /* AOS_RPC_H */
