#include <stdint.h>
#include <string.h>
#include <aos/types.h>
#include <aos/driver.h>
#include <aos/ipc.h>
#include <aos/syscalls.h>
#include <aos/auth.h>
#include <aos/shm.h>
#include "aos_rpc.h"

static apid_t auth_driver_pid = 0;

void auth_init(void) {
    (void)aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH);
}

int auth_get_user(auth_id_t in, auth_idex_t* out) {
    if (!out) return AUTH_ERR_USER;
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(auth_idex_t),
                                        auth_driver_pid, &shm_vaddr);
    if (!shm_id) return AUTH_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_GET_USER;
    req.param2 = in.raw;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
    if (res == AUTH_ERR_OK) {
        memcpy(out, shm_vaddr, sizeof(auth_idex_t));
    }
    shm_free(shm_id);
    return res;
}

int auth_get_user_by_name(const char* in, auth_idex_t* out) {
    if (!out || !in) return AUTH_ERR_USER;
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(auth_idex_t),
                                        auth_driver_pid, &shm_vaddr);
    if (!shm_id) return AUTH_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    /* NOTE: the auth driver expects the SHM id in param2 and the
     * name in data for *_BY_NAME commands (see authdriver.c). */
    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_GET_USER_BY_NAME;
    req.param2 = shm_id;
    strlcpy((char*)req.data, in, sizeof(req.data));

    int res = aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
    if (res == AUTH_ERR_OK) {
        memcpy(out, shm_vaddr, sizeof(auth_idex_t));
    }
    shm_free(shm_id);
    return res;
}

int auth_add_user(auth_idex_t* inout) {
    if (!inout) return AUTH_ERR_USER;
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(auth_idex_t),
                                        auth_driver_pid, &shm_vaddr);
    if (!shm_id) return AUTH_ERR_UNKNOWN;

    memcpy(shm_vaddr, inout, sizeof(auth_idex_t));

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_ADD_USER;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
    if (res == AUTH_ERR_OK) {
        memcpy(inout, shm_vaddr, sizeof(auth_idex_t));
    }
    shm_free(shm_id);
    return res;
}

int auth_del_user(auth_id_t in) {
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_DEL_USER;
    req.param2 = in.raw;

    return aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
}

int auth_get_group(auth_id_t in, auth_grpex_t* out) {
    if (!out) return AUTH_ERR_USER;
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(auth_grpex_t),
                                        auth_driver_pid, &shm_vaddr);
    if (!shm_id) return AUTH_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_GET_GROUP;
    req.param2 = in.raw;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
    if (res == AUTH_ERR_OK) {
        memcpy(out, shm_vaddr, sizeof(auth_grpex_t));
    }
    shm_free(shm_id);
    return res;
}

int auth_get_group_by_name(const char* in, auth_grpex_t* out) {
    if (!out || !in) return AUTH_ERR_USER;
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(auth_grpex_t),
                                        auth_driver_pid, &shm_vaddr);
    if (!shm_id) return AUTH_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    /* NOTE: see auth_get_user_by_name() — SHM id goes in param2. */
    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_GET_GROUP_BY_NAME;
    req.param2 = shm_id;
    strlcpy((char*)req.data, in, sizeof(req.data));

    int res = aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
    if (res == AUTH_ERR_OK) {
        memcpy(out, shm_vaddr, sizeof(auth_grpex_t));
    }
    shm_free(shm_id);
    return res;
}

int auth_add_group(auth_grpex_t* inout) {
    if (!inout) return AUTH_ERR_USER;
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(auth_grpex_t),
                                        auth_driver_pid, &shm_vaddr);
    if (!shm_id) return AUTH_ERR_UNKNOWN;

    memcpy(shm_vaddr, inout, sizeof(auth_grpex_t));

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_ADD_GROUP;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
    if (res == AUTH_ERR_OK) {
        memcpy(inout, shm_vaddr, sizeof(auth_grpex_t));
    }
    shm_free(shm_id);
    return res;
}

int auth_del_group(auth_id_t in) {
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_DEL_GROUP;
    req.param2 = in.raw;

    return aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
}

int auth_get_members(auth_id_t in, uint32_t index, auth_members_t* out) {
    if (!out) return AUTH_ERR_USER;
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(auth_members_t),
                                        auth_driver_pid, &shm_vaddr);
    if (!shm_id) return AUTH_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_GET_MEMBERS;
    req.param2 = in.raw;
    req.param3 = index;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
    if (res == AUTH_ERR_OK) {
        memcpy(out, shm_vaddr, sizeof(auth_members_t));
    }
    shm_free(shm_id);
    return res;
}

int authbase_load(uint8_t* buf, uint64_t len) {
    if (!buf || !len) return AUTH_ERR_USER;
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc((size_t)len,
                                        auth_driver_pid, &shm_vaddr);
    if (!shm_id) return AUTH_ERR_UNKNOWN;

    memcpy(shm_vaddr, buf, (size_t)len);

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_LOAD;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
    shm_free(shm_id);
    return res;
}

int authbase_save(uint8_t* buf, uint64_t len) {
    if (!buf || !len) return AUTH_ERR_USER;
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc((size_t)len,
                                        auth_driver_pid, &shm_vaddr);
    if (!shm_id) return AUTH_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_SAVE;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
    if (res == AUTH_ERR_OK) {
        memcpy(buf, shm_vaddr, (size_t)len);
    }
    shm_free(shm_id);
    return res;
}

int auth_set_id(apid_t pid, auth_id_t id) {
    if (aos_rpc_ensure_pid(&auth_driver_pid, DT_AUTH) != DRV_ERR_OK)
        return AUTH_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = AUTH_CMD_SET_ID;
    req.param2 = (uint64_t)pid;
    req.param3 = id.raw;

    return aos_rpc_call(auth_driver_pid, MSG_TYPE_AUTH, &req, &resp);
}
