#include <stdint.h>
#include <string.h>
#include <aos/types.h>
#include <aos/syscalls.h>
#include <aos/driver.h>
#include <aos/ipc.h>
#include <aos/shm.h>
#include <aos/videodriver.h>
#include "aos_rpc.h"

static apid_t video_driver_pid = 0;

void video_init(void) {
    (void)aos_rpc_ensure_pid(&video_driver_pid, DT_VIDEO);
}

int video_set_backbuffer(uint64_t shm_id) {
    if (!shm_id) return VIDEO_ERR_UNKNOWN;
    if (aos_rpc_ensure_pid(&video_driver_pid, DT_VIDEO) != DRV_ERR_OK)
        return VIDEO_ERR_NOCOMM;

    if (shm_allow(shm_id, video_driver_pid) != SYS_RES_OK)
        return VIDEO_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VIDEO_CMD_SET_BACKBUFFER;
    *(uint64_t*)(req.data) = shm_id;

    return aos_rpc_call(video_driver_pid, MSG_TYPE_VIDEO, &req, &resp);
}

int video_flush_rects(video_rect_t* rects, uint32_t count) {
    if (!rects || count == 0) return 0;
    if (aos_rpc_ensure_pid(&video_driver_pid, DT_VIDEO) != DRV_ERR_OK)
        return VIDEO_ERR_NOCOMM;

    size_t size = (size_t)count * sizeof(video_rect_t);
    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(size, video_driver_pid, &shm_vaddr);
    if (!shm_id) return VIDEO_ERR_UNKNOWN;

    memcpy(shm_vaddr, rects, size);

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VIDEO_CMD_FLUSH_RECTS;
    req.param2 = count;
    *(uint64_t*)(req.data) = shm_id;

    int result = aos_rpc_call(video_driver_pid, MSG_TYPE_VIDEO, &req, &resp);

    shm_free(shm_id);
    return result;
}

int video_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                    uint32_t color) {
    if (aos_rpc_ensure_pid(&video_driver_pid, DT_VIDEO) != DRV_ERR_OK)
        return VIDEO_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VIDEO_CMD_FILL_RECT;
    req.param2 = ((uint64_t)(x & 0xFFFF) << 16) | (y & 0xFFFF);
    req.param3 = ((uint64_t)(w & 0xFFFF) << 16) | (h & 0xFFFF);
    *(uint32_t*)(req.data) = color;

    return aos_rpc_call(video_driver_pid, MSG_TYPE_VIDEO, &req, &resp);
}

int video_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
               const void* pixels, uint64_t size_bytes) {
    if (!pixels || size_bytes == 0) return VIDEO_ERR_UNKNOWN;
    if (aos_rpc_ensure_pid(&video_driver_pid, DT_VIDEO) != DRV_ERR_OK)
        return VIDEO_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc((size_t)size_bytes,
                                        video_driver_pid, &shm_vaddr);
    if (!shm_id) return VIDEO_ERR_UNKNOWN;

    memcpy(shm_vaddr, pixels, (size_t)size_bytes);

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VIDEO_CMD_BLIT;
    req.param2 = ((uint64_t)(x & 0xFFFF) << 16) | (y & 0xFFFF);
    req.param3 = ((uint64_t)(w & 0xFFFF) << 16) | (h & 0xFFFF);
    *(uint64_t*)(req.data) = shm_id;

    int result = aos_rpc_call(video_driver_pid, MSG_TYPE_VIDEO, &req, &resp);

    shm_free(shm_id);
    return result;
}
