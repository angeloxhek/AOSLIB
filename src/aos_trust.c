/*
 * aos_trust.c — DT_TRUST client module.
 *
 * Modeled on the auth module (aos_auth.c): the driver PID is resolved
 * and cached on first use, every request is zeroed before use and the
 * SHM region is shared with the driver in one step (no leaks on any
 * error path). Naming stays native (trust_*) and never collides with
 * POSIX/C-standard names.
 */
#include <stdint.h>
#include <string.h>

#include <aos/types.h>
#include <aos/driver.h>
#include <aos/ipc.h>
#include <aos/shm.h>
#include <aos/trust.h>
#include "aos_rpc.h"

static apid_t trust_driver_pid = 0;

void trust_init(void) {
    (void)aos_rpc_ensure_pid(&trust_driver_pid, DT_TRUST);
}

int trust_check_start(const uint8_t sha256[32], const aos_driver_info_t* info) {
    if (!sha256 || !info) return TRUST_ERR_INVALID;

    if (aos_rpc_ensure_pid(&trust_driver_pid, DT_TRUST) != DRV_ERR_OK)
        return TRUST_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(aos_driver_info_t) + 32,
                                        trust_driver_pid, &shm_vaddr);
    if (!shm_id) return TRUST_ERR_UNKNOWN;

    memcpy(shm_vaddr, info, sizeof(aos_driver_info_t));
    memcpy((uint8_t*)shm_vaddr + sizeof(aos_driver_info_t), sha256, 32);

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = TRUST_CMD_CHECK_START;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(trust_driver_pid, MSG_TYPE_TRUST, &req, &resp);
    shm_free(shm_id);
    return res;
}
