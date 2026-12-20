/* Platform-independent wrappers around the kernel syscall ABI.
 *
 * The actual syscall() trampoline lives in src/arch/<arch>/hal_syscall.c
 * (x86_64: src/arch/x86_64/hal_syscall.c); the kernel side of the ABI
 * is implemented in the kernel itself. Keeping the trampoline out of
 * this file keeps everything here portable.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <aos/types.h>
#include <aos/ipc.h>
#include <aos/driver.h>
#include <aos/sysinfo.h>
#include <aos/syscalls.h>
#include <aos/process.h>
#include <aos/vfs.h>
#include <aos/auth.h>

void sysprint(const char* str) {
    if (!str) return;
    syscall(SYS_PRINT, (uint64_t)str, 0, 0, 0, 0);
}

int64_t __ipc_recv(message_t* out_msg) {
    return syscall(SYS_IPC_RECV, (uint64_t)out_msg, 0, 0, 0, 0);
}

int64_t __ipc_tryrecv(message_t* out_msg) {
    return syscall(SYS_IPC_TRYRECV, (uint64_t)out_msg, 0, 0, 0, 0);
}

int64_t ipc_send(apid_t dest_pid, message_t* msg) {
    return syscall(SYS_IPC_SEND, (uint64_t)dest_pid, (uint64_t)msg, 0, 0, 0);
}

int64_t ipc_reply(message_t* in_msg, message_t* out_msg) {
    return syscall(SYS_IPC_REPLY, (uint64_t)in_msg, (uint64_t)out_msg, 0, 0, 0);
}

int64_t ipc_requeue(message_t* msg) {
    return syscall(SYS_IPC_REQUEUE, (uint64_t)msg, 0, 0, 0, 0);
}

apid_t get_driver_pid(driver_type_t type) {
    return (apid_t)syscall(SYS_GET_DRIVER_PID, (uint64_t)type, 0, 0, 0, 0);
}

apid_t get_driver_pid_name(const char* name) {
    if (!name) return 0;
    return (apid_t)syscall(SYS_GET_DRIVER_PID_BY_NAME, (uint64_t)name, 0, 0, 0, 0);
}

static uint64_t poll_driver_pid(void* arg) {
    if (!arg) return 0;
    return get_driver_pid(*(driver_type_t*)arg);
}

/*
 * Pure helper: resolve (and cache-free) the PID of a driver that may
 * still be starting up. Polls get_driver_pid() until it reports a valid
 * PID or the timeout expires; returns the PID or 0 on timeout.
 */
uint64_t aos_wait_driver(driver_type_t type, uint64_t timeout_ms) {
    uint64_t pid = 0;
    sleep_while_zero(poll_driver_pid, &type, timeout_ms, &pid);
    return pid;
}

int get_sysinfo(system_info_t* info) {
    if (!info) return SYS_RES_INVALID;
    return (int)syscall(SYS_GET_SYSTEM_INFO, (uint64_t)info, 0, 0, 0, 0);
}

uint64_t get_system_ticks(void) {
    system_info_t info;
    int res = get_sysinfo(&info);
    return res ? 0 : info.uptime;
}

void* syscall_sbrk(intptr_t increment) {
    return (void*)syscall(SYS_SBRK, (uint64_t)(uintptr_t)increment, 0, 0, 0, 0);
}

/* ------------------------------------------------------------------ */
/* User-space IPC pending queue                                        */
/*                                                                     */
/* Messages that do not match the current ipc_recv_ex() filter are   */
/* buffered here (in arrival order) so they are not lost. All queue   */
/* operations are single-threaded per process; no locking is needed.  */
/* ------------------------------------------------------------------ */

typedef struct msg_node {
    message_t msg;
    struct msg_node* next;
} msg_node_t;

static msg_node_t* pending_head = NULL;
static msg_node_t* pending_tail = NULL;
static uint64_t ipc_cursor = 0;

static void queue_message(message_t msg) {
    msg_node_t* node = (msg_node_t*)malloc(sizeof(msg_node_t));
    if (!node) {
        sysprint("[!] Critical: IPC buffer malloc failed, message dropped\n");
        return;
    }
    node->msg = msg;
    node->next = NULL;

    if (pending_tail) {
        pending_tail->next = node;
        pending_tail = node;
    } else {
        pending_head = pending_tail = node;
    }
}

/* A queued message matches the filter when every non-wildcard field
 * is equal. pid/type/subtype/id == 0 and flags == 0 are wildcards. */
static int ipc_msg_matches(const message_t* msg, apid_t pid,
                           msg_type_t type, msg_subtype_t subtype,
                           uint64_t id, uint64_t flags) {
    if (!msg) return 0;
    if (pid != 0 && msg->sender_pid != pid) return 0;
    if (type != MSG_TYPE_NONE && msg->type != type) return 0;
    if (subtype != MSG_SUBTYPE_NONE && msg->subtype != subtype) return 0;
    if (id != 0 && id != msg->id) return 0;
    if (flags != 0 && (flags & msg->flags) != flags) return 0;
    return 1;
}

/* Remove and return the head node (or NULL when the queue is empty). */
static msg_node_t* ipc_pop_head(void) {
    msg_node_t* head = pending_head;
    if (!head) return NULL;
    pending_head = head->next;
    if (!pending_head) pending_tail = NULL;
    head->next = NULL;
    return head;
}

/* Search the pending queue for the first matching message, unlink
 * it and copy it to *out_msg. Returns 1 when found, 0 otherwise. */
static int ipc_take_matching(apid_t pid, msg_type_t type,
                             msg_subtype_t subtype, uint64_t id,
                             uint64_t flags, message_t* out_msg) {
    msg_node_t* curr = pending_head;
    msg_node_t* prev = NULL;

    while (curr) {
        if (ipc_msg_matches(&curr->msg, pid, type, subtype, id, flags)) {
            if (out_msg) *out_msg = curr->msg;
            if (prev) prev->next = curr->next;
            else pending_head = curr->next;
            if (curr == pending_tail) pending_tail = prev;
            free(curr);
            return 1;
        }
        prev = curr;
        curr = curr->next;
    }
    return 0;
}

uint64_t get_ipc_count(void) {
    uint64_t count = 0;
    msg_node_t* curr = pending_head;
    while (curr) {
        count++;
        curr = curr->next;
    }
    return count + AOS_GET_PEB()->pending_msgs;
}

void ipc_sync(void) {
    message_t msg;
    while (__ipc_tryrecv(&msg) == SYS_RES_OK) {
        queue_message(msg);
    }
}

void ipc_recv(message_t* out_msg) {
    msg_node_t* head = ipc_pop_head();
    if (head) {
        if (out_msg) *out_msg = head->msg;
        free(head);
        return;
    }
    __ipc_recv(out_msg);
}

int64_t ipc_tryrecv(message_t* out_msg) {
    msg_node_t* head = ipc_pop_head();
    if (head) {
        if (out_msg) *out_msg = head->msg;
        free(head);
        return SYS_RES_OK;
    }
    return __ipc_tryrecv(out_msg);
}

void ipc_recv_ex(apid_t pid, msg_type_t type, msg_subtype_t subtype,
                 uint64_t id, uint64_t flags, message_t* out_msg) {
    if (ipc_take_matching(pid, type, subtype, id, flags, out_msg)) return;

    while (1) {
        message_t temp_msg;
        __ipc_recv(&temp_msg);
        if (ipc_msg_matches(&temp_msg, pid, type, subtype, id, flags)) {
            if (out_msg) *out_msg = temp_msg;
            return;
        }
        queue_message(temp_msg);
    }
}

int ipc_tryrecv_ex(apid_t pid, msg_type_t type, msg_subtype_t subtype,
                   uint64_t id, uint64_t flags, message_t* out_msg) {
    if (ipc_take_matching(pid, type, subtype, id, flags, out_msg)) return 0;

    message_t temp_msg;
    while (__ipc_tryrecv(&temp_msg) == SYS_RES_OK) {
        if (ipc_msg_matches(&temp_msg, pid, type, subtype, id, flags)) {
            if (out_msg) *out_msg = temp_msg;
            return 0;
        }
        queue_message(temp_msg);
    }

    return -1;
}

void ipc_seek(int64_t offset, seek_whence_t whence) {
    uint64_t total = get_ipc_count();
    if (whence == AOS_SEEK_SET) {
        ipc_cursor = (offset < 0) ? 0 : (uint64_t)offset;
    } else if (whence == AOS_SEEK_CUR) {
        if (offset < 0) {
            uint64_t back = (uint64_t)(-offset);
            ipc_cursor = (ipc_cursor > back) ? ipc_cursor - back : 0;
        } else {
            ipc_cursor += (uint64_t)offset;
        }
    } else if (whence == AOS_SEEK_END) {
        if (offset < 0) {
            uint64_t back = (uint64_t)(-offset);
            ipc_cursor = (total > back) ? total - back : 0;
        } else {
            ipc_cursor = total + (uint64_t)offset;
        }
    }
    if (ipc_cursor > total) ipc_cursor = total;
}

int ipc_get_at(uint64_t index, message_t* out) {
    if (!out) return SYS_RES_INVALID;
    msg_node_t* curr = pending_head;
    for (uint64_t i = 0; i < index && curr; i++) {
        curr = curr->next;
    }
    if (!curr) return SYS_RES_INVALID;
    *out = curr->msg;
    return SYS_RES_OK;
}

int ipc_set_limit(apid_t pid, uint64_t new_limit) {
    return (int)syscall(SYS_SET_IPC_LIMIT, (uint64_t)pid, new_limit, 0, 0, 0);
}

int get_proc_info(apid_t pid, proc_info_user_t* out_info) {
    return (int)syscall(SYS_GET_PROC_INFO, (uint64_t)pid, (uint64_t)out_info, 0, 0, 0);
}

int get_thread_info(atid_t tid, thread_info_user_t* out_info) {
    return (int)syscall(SYS_GET_THREAD_INFO, (uint64_t)tid, (uint64_t)out_info, 0, 0, 0);
}

int get_pid_list(apid_t* buff, size_t* count) {
    return (int)syscall(SYS_GET_PID_LIST, (uint64_t)buff, (uint64_t)count, 0, 0, 0);
}

int get_tid_list(apid_t pid, atid_t* buff, size_t* count) {
    return (int)syscall(SYS_GET_TID_LIST, (uint64_t)pid, (uint64_t)buff, (uint64_t)count, 0, 0);
}

void thread_yield(void) {
    syscall(SYS_YIELD, 0, 0, 0, 0, 0);
}

int get_time_info(time_info_t* info) {
    if (!info) return SYS_RES_INVALID;
    return (int)syscall(SYS_GET_TIME_INFO, (uint64_t)info, 0, 0, 0, 0);
}

/* ------------------------------------------------------------------ */
/* spawn/exec helpers                                                  */
/* ------------------------------------------------------------------ */

/* assoc.conf is a small text file; refuse absurd sizes instead of
 * allocating whatever the (possibly corrupt) stat reports. */
#define AOS_ASSOC_MAX_SIZE (64u * 1024u)
/* Kernel rejects spawn images larger than 1 GiB (SYS_SPAWN). */
#define AOS_SPAWN_MAX_SIZE 0x40000000u
/* Read files in bounded chunks: each vfs_read() allocates a SHM
 * region of `count` bytes, so one huge request would fail. */
#define AOS_READ_CHUNK (64u * 1024u)

static int get_file_association(const char* filepath, char* out_app_path,
                                size_t max_len) {
    if (!filepath || !out_app_path || max_len == 0) return 0;

    /* Extension = text after the last dot *in the final path
     * component* (a dot in a directory name must not count). */
    const char* slash = strrchr(filepath, '/');
    const char* base = slash ? slash + 1 : filepath;
    const char* dot = strrchr(base, '.');
    if (dot && strcasecmp(dot, ".elf") == 0) return 0;

    int fd = vfs_open("/boot/configs/assoc.conf", VFS_FREAD);
    if (fd < 0) return 0;

    vfs_stat_info_t st;
    if (vfs_stat(fd, &st) != 0 || st.size_bytes == 0 ||
        st.size_bytes > AOS_ASSOC_MAX_SIZE) {
        vfs_close(fd);
        return 0;
    }

    char* buf = (char*)malloc((size_t)st.size_bytes + 1);
    if (!buf) {
        vfs_close(fd);
        return 0;
    }

    uint64_t total_read = 0;
    while (total_read < st.size_bytes) {
        uint64_t remaining = st.size_bytes - total_read;
        int chunk = (remaining > AOS_READ_CHUNK)
                        ? (int)AOS_READ_CHUNK : (int)remaining;
        int r = vfs_read(fd, buf + total_read, chunk);
        if (r <= 0) break;
        total_read += (uint64_t)r;
    }
    vfs_close(fd);

    if (total_read != st.size_bytes) {
        free(buf);
        return 0;
    }
    buf[st.size_bytes] = '\0';

    int found = 0;
    char default_app[256] = {0};
    char* line = buf;

    while (*line) {
        while (*line == ' ' || *line == '\r' || *line == '\n') line++;
        if (!*line) break;

        char* eol = strchr(line, '\n');
        if (eol) *eol = '\0';

        if (*line != '#') {
            char* eq = strchr(line, '=');
            if (eq) {
                *eq = '\0';
                char* ext = line;
                char* app = eq + 1;

                char* r = strchr(app, '\r');
                if (r) *r = '\0';

                if (dot && strcasecmp(ext, dot) == 0) {
                    strlcpy(out_app_path, app, max_len);
                    found = 1;
                    break;
                } else if (strcmp(ext, "*") == 0) {
                    strlcpy(default_app, app, sizeof(default_app));
                }
            }
        }

        if (!eol) break;
        line = eol + 1;
    }

    if (!found && default_app[0] != '\0') {
        strlcpy(out_app_path, default_app, max_len);
        found = 1;
    }

    free(buf);
    return found;
}

/* Load a whole file into a freshly allocated buffer (caller frees).
 * On success returns SYS_RES_OK and fills out_data/out_size and
 * out_name (NUL-terminated, truncated to name_cap). */
static int load_spawn_image(const char* path, char** out_data,
                            uint64_t* out_size, char* out_name,
                            size_t name_cap) {
    if (!path || !out_data || !out_size || !out_name || name_cap == 0)
        return SYS_RES_INVALID;

    int fd = vfs_open(path, VFS_FREAD);
    if (fd < 0) return fd;

    vfs_stat_info_t st;
    if (vfs_stat(fd, &st) != 0) {
        vfs_close(fd);
        return SYS_RES_DRV_ERR;
    }

    uint64_t size = st.size_bytes;
    if (size == 0 || size > AOS_SPAWN_MAX_SIZE) {
        vfs_close(fd);
        return SYS_RES_RANGE;
    }

    strlcpy(out_name, st.name, name_cap);

    /* +1 for the terminating NUL (never write past the allocation). */
    char* data = (char*)calloc((size_t)size + 1, sizeof(char));
    if (!data) {
        vfs_close(fd);
        return SYS_RES_KERNEL_ERR;
    }

    uint64_t total_read = 0;
    while (total_read < size) {
        uint64_t remaining = size - total_read;
        int chunk = (remaining > AOS_READ_CHUNK)
                        ? (int)AOS_READ_CHUNK : (int)remaining;
        int r = vfs_read(fd, data + total_read, chunk);
        if (r <= 0) break;
        total_read += (uint64_t)r;
    }
    vfs_close(fd);

    if (total_read != size) {
        free(data);
        return SYS_RES_DRV_ERR;
    }
    data[size] = '\0';

    *out_data = data;
    *out_size = size;
    return SYS_RES_OK;
}

static int sysspawn_impl(const char* path, startup_info_t* info,
                         apid_t* respid, int allow_assoc) {
    if (!path || !info) return SYS_RES_INVALID;

    if (allow_assoc) {
        char app_path[256];
        if (get_file_association(path, app_path, sizeof(app_path))) {
            char* new_argv[] = { app_path, (char*)path, NULL };

            startup_info_t new_info;
            memcpy(&new_info, info, sizeof(startup_info_t));
            new_info.type = STARTUP_MAIN;
            new_info.data.main.argc = 2;
            new_info.data.main.argv = new_argv;
            new_info.data.main.envc = 0;
            new_info.data.main.envp = NULL;

            /* allow_assoc=0: the handler binary itself is never
             * re-associated (prevents infinite recursion when the
             * association maps to a non-.elf path). */
            return sysspawn_impl(app_path, &new_info, respid, 0);
        }
    }

    char* data = NULL;
    uint64_t size = 0;
    char name[256];
    int res = load_spawn_image(path, &data, &size, name, sizeof(name));
    if (res != SYS_RES_OK) return res;

    spawn_args_t args;
    args.name = name;
    args.data = (uint8_t*)data;
    args.size = (size_t)size;
    args.info = info;

    /* The kernel copies the image synchronously during SYS_SPAWN,
     * so the buffer can (and must) be freed afterwards. */
    res = sysspawnex(&args, respid);
    free(data);
    return res;
}

int sysspawn(const char* path, startup_info_t* info, apid_t* respid) {
    return sysspawn_impl(path, info, respid, 1);
}

int sysspawnex(spawn_args_t* args, apid_t* respid) {
    if (!args) return SYS_RES_INVALID;
    return (int)syscall(SYS_SPAWN, (uint64_t)args, (uint64_t)respid, 0, 0, 0);
}

uint32_t sysfork(void) {
    return (uint32_t)syscall(SYS_FORK, 0, 0, 0, 0, 0);
}

static int sysexec_impl(const char* path, startup_info_t* info,
                        int allow_assoc) {
    if (!path || !info) return SYS_RES_INVALID;

    if (allow_assoc) {
        char app_path[256];
        if (get_file_association(path, app_path, sizeof(app_path))) {
            char* new_argv[] = { app_path, (char*)path, NULL };

            startup_info_t new_info;
            memcpy(&new_info, info, sizeof(startup_info_t));
            new_info.type = STARTUP_MAIN;
            new_info.data.main.argc = 2;
            new_info.data.main.argv = new_argv;
            new_info.data.main.envc = 0;
            new_info.data.main.envp = NULL;

            return sysexec_impl(app_path, &new_info, 0);
        }
    }

    char* data = NULL;
    uint64_t size = 0;
    char name[256];
    int res = load_spawn_image(path, &data, &size, name, sizeof(name));
    if (res != SYS_RES_OK) return res;

    spawn_args_t args;
    args.name = name;
    args.data = (uint8_t*)data;
    args.size = (size_t)size;
    args.info = info;

    res = sysexecex(&args);
    free(data);
    return res;
}

int sysexec(const char* path, startup_info_t* info) {
    return sysexec_impl(path, info, 1);
}

int sysexecex(spawn_args_t* args) {
    if (!args) return SYS_RES_INVALID;
    return (int)syscall(SYS_EXEC, (uint64_t)args, 0, 0, 0, 0);
}

void syssleep(uint64_t ms) {
    syscall(SYS_SLEEP, ms, 0, 0, 0, 0);
}

int sysedit_sys_flags(uint32_t flags) {
    return (int)syscall(SYS_EDIT_SYSTEM_FLAGS, (uint64_t)flags, 0, 0, 0, 0);
}

int sysmap_phys(uintptr_t phys_addr, size_t size_bytes, uintptr_t* out_vaddr) {
    if (!out_vaddr) return SYS_RES_INVALID;
    return (int)syscall(SYS_MAP_PHYS, (uint64_t)phys_addr, (uint64_t)size_bytes, (uint64_t)out_vaddr, 0, 0);
}

int sysget_spec_info(uint64_t info_id, void* out_buffer, size_t size) {
    if (!out_buffer) return SYS_RES_INVALID;
    return (int)syscall(SYS_GET_SPEC_INFO, info_id, (uint64_t)out_buffer, (uint64_t)size, 0, 0);
}

int sysset_process_auth(apid_t target_pid, auth_id_t user) {
    return (int)syscall(SYS_SET_PROCESS_AUTH, (uint64_t)target_pid, user.raw, 0, 0, 0);
}

int set_thread_state(atid_t tid, thread_state_t state) {
    return (int)syscall(SYS_SET_THREAD_STATE, (uint64_t)tid, (uint64_t)state, 0, 0, 0);
}

int set_thread_priority(atid_t target_tid, thread_prio_t priority) {
    return (int)syscall(SYS_SET_THREAD_PRIORITY, (uint64_t)target_tid, (uint64_t)priority, 0, 0, 0);
}

int set_driver_status(apid_t target_pid, driver_status_t status) {
    return (int)syscall(SYS_SET_DRIVER_STATUS, (uint64_t)target_pid, (uint64_t)status, 0, 0, 0);
}

driver_type_t dt_from_str(const char* str) {
    if (!str) return DT_USER;
    if (strcmp(str, "DT_WND") == 0) return DT_WND;
    if (strcmp(str, "DT_VIDEO") == 0) return DT_VIDEO;
    if (strcmp(str, "DT_INPUT") == 0) return DT_INPUT;
    if (strcmp(str, "DT_VFS") == 0) return DT_VFS;
    if (strcmp(str, "DT_AUTH") == 0) return DT_AUTH;
    if (strcmp(str, "DT_INIT") == 0) return DT_INIT;
    if (strcmp(str, "DT_PCI") == 0) return DT_PCI;
    if (strcmp(str, "DT_TRUST") == 0) return DT_TRUST;
    return DT_USER;
}
