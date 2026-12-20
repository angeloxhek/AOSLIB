#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <aos/types.h>
#include <aos/syscalls.h>
#include <aos/driver.h>
#include <aos/ipc.h>
#include <aos/shm.h>
#include <aos/window.h>
#include <agfx_ui.h>
#include "aos_rpc.h"

static apid_t wnd_driver_pid = 0;

/* The window manager may still be starting when the first window is
 * created. Retry a bounded number of times (yielding between tries)
 * instead of spinning forever when the driver never appears. */
#define WND_RPC_MAX_RETRIES 100

static int wnd_rpc_call(message_t* req, message_t* resp) {
    if (aos_rpc_ensure_pid(&wnd_driver_pid, DT_WND) != DRV_ERR_OK)
        return WND_ERR_NOCOMM;
    if (!req || !resp) return SYS_RES_INVALID;

    memset(resp, 0, sizeof(*resp));
    req->type = MSG_TYPE_WND;

    int64_t id = SYS_RES_NOTFOUND;
    for (int attempt = 0; attempt < WND_RPC_MAX_RETRIES; attempt++) {
        id = ipc_send(wnd_driver_pid, req);
        if (id != SYS_RES_NOTFOUND) break;
        thread_yield();
    }
    if (id < 0) return (int)id;

    ipc_recv_ex(wnd_driver_pid, MSG_TYPE_WND, MSG_SUBTYPE_NONE,
                (uint64_t)id, MSG_FLAG_NONE, resp);
    return (int)resp->param1;
}

window_t* window_create(int x, int y, int w, int h, uint32_t flags) {
    if (w <= 0 || h <= 0) return NULL;
    if (aos_rpc_ensure_pid(&wnd_driver_pid, DT_WND) != DRV_ERR_OK)
        return NULL;

    window_t* win = (window_t*)malloc(sizeof(window_t));
    if (!win) return NULL;
    memset(win, 0, sizeof(*win));

    win->w = w;
    win->h = h;

    uint64_t frame_size = (uint64_t)(uint32_t)w * (uint32_t)h * 4u;
    if (frame_size == 0 ||
        frame_size > (uint64_t)((size_t)-1) / 2) {
        free(win);
        return NULL;
    }
    win->shm_id = shm_alloc((size_t)(frame_size * 2), (void**)&win->buffer);
    if (!win->shm_id || !win->buffer) {
        if (win->shm_id) shm_free(win->shm_id);
        free(win);
        return NULL;
    }

    if (shm_allow(win->shm_id, wnd_driver_pid) != SYS_RES_OK) {
        shm_free(win->shm_id);
        free(win);
        return NULL;
    }

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = WND_CMD_CREATE;

    wnd_create_req_t* _req = (wnd_create_req_t*)req.data;
    _req->x = x;
    _req->y = y;
    _req->width = (uint32_t)w;
    _req->height = (uint32_t)h;
    _req->flags = flags;
    _req->shm_id = win->shm_id;

    int res = wnd_rpc_call(&req, &resp);

    if (res == WND_ERR_OK) {
        win->win_id = (int)resp.param2;
        return win;
    }

    shm_free(win->shm_id);
    free(win);
    return NULL;
}

void window_flush(window_t* win) {
    if (!win) return;
    if (aos_rpc_ensure_pid(&wnd_driver_pid, DT_WND) != DRV_ERR_OK) return;

    uint64_t frame_size = (uint64_t)(uint32_t)win->w * (uint32_t)win->h * 4u;
    uint8_t* back_buffer = (uint8_t*)win->buffer;
    uint8_t* front_buffer = back_buffer + frame_size;

    hal_memcpy_toio(front_buffer, back_buffer, (size_t)frame_size);

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_SEND;
    req.param1 = WND_CMD_FLUSH;
    req.param2 = (uint64_t)win->win_id;
    (void)wnd_rpc_call(&req, &resp);
}

int get_screen_info(screen_info_t* info) {
    if (!info) return WND_ERR_UNKNOWN;
    if (aos_rpc_ensure_pid(&wnd_driver_pid, DT_WND) != DRV_ERR_OK)
        return WND_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = WND_CMD_GET_SCREEN_INFO;

    int res = wnd_rpc_call(&req, &resp);

    if (res == WND_ERR_OK) {
        info->width = (uint16_t)(resp.param2 >> 16);
        info->height = (uint16_t)(resp.param2 & 0xFFFF);
    }
    return res;
}

void window_destroy(window_t* win) {
    if (!win) return;

    /* Always release local resources, even when the driver is gone. */
    if (aos_rpc_pid_valid(wnd_driver_pid)) {
        message_t req;
        message_t resp;
        memset(&req, 0, sizeof(req));
        memset(&resp, 0, sizeof(resp));

        req.subtype = MSG_SUBTYPE_QUERY;
        req.param1 = WND_CMD_DESTROY;
        req.param2 = (uint64_t)win->win_id;

        (void)wnd_rpc_call(&req, &resp);
    }

    if (win->shm_id) shm_free(win->shm_id);
    free(win);
}

int get_system_theme(void* out_theme) {
    if (!out_theme) return WND_ERR_UNKNOWN;
    if (aos_rpc_ensure_pid(&wnd_driver_pid, DT_WND) != DRV_ERR_OK)
        return WND_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(agfx_ui_theme_t),
                                        wnd_driver_pid, &shm_vaddr);
    if (!shm_id) return WND_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = WND_CMD_GET_THEME;
    *(uint64_t*)(req.data) = shm_id;

    int res = wnd_rpc_call(&req, &resp);

    if (res == WND_ERR_OK) {
        memcpy(out_theme, shm_vaddr, sizeof(agfx_ui_theme_t));
    }

    shm_free(shm_id);
    return res;
}

int agfx_get_system_theme_hook(agfx_ui_theme_t* out_theme) {
    return get_system_theme((void*)out_theme);
}
