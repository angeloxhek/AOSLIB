#include <stdint.h>
#include <string.h>
#include <aos/types.h>
#include <aos/syscalls.h>
#include <aos/driver.h>
#include <aos/ipc.h>
#include <aos/shm.h>
#include <aos/vfs.h>
#include "aos_rpc.h"

static apid_t vfs_driver_pid = 0;

void vfs_init(void) {
    (void)aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS);
}

int vfs_open(const char* path, uint32_t flags) {
    if (!path) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    size_t len = strnlen(path, sizeof(((message_t*)0)->data));
    if (len >= sizeof(((message_t*)0)->data)) return VFS_ERR_PERM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_OPEN;
    req.param2 = flags;
    memcpy(req.data, path, len + 1);

    if (aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp) == VFS_ERR_OK) {
        return (int)resp.param2; /* fd */
    }
    return (int)resp.param1;
}

int vfs_openat(int dir_fd, const char* name, uint32_t flags) {
    if (dir_fd < 0 || !name) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    size_t len = strnlen(name, sizeof(((message_t*)0)->data));
    if (len >= sizeof(((message_t*)0)->data)) return VFS_ERR_PERM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_OPENAT;
    req.param2 = flags;
    req.param3 = (uint64_t)dir_fd;
    memcpy(req.data, name, len + 1);

    if (aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp) == VFS_ERR_OK) {
        return (int)resp.param2; /* fd */
    }
    return (int)resp.param1;
}

int vfs_close(int fd) {
    if (fd < 0) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_CLOSE;
    req.param2 = (uint64_t)fd;

    return aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
}

int vfs_read(int fd, void* buf, int count) {
    if (count == 0) return 0;
    if (fd < 0 || !buf || count < 0) return -1;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc((size_t)count,
                                        vfs_driver_pid, &shm_vaddr);
    if (!shm_id) return -1;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_READ;
    req.param2 = (uint64_t)fd;
    req.param3 = (uint64_t)count;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
    int bytes_read = res;
    if (res == VFS_ERR_OK) {
        bytes_read = (int)resp.param2;
        /* Never trust the driver blindly: clamp to the request size
         * so a buggy/malicious reply cannot overflow `buf`. */
        if (bytes_read < 0) bytes_read = 0;
        if (bytes_read > count) bytes_read = count;
        if (bytes_read > 0) {
            memcpy(buf, shm_vaddr, (size_t)bytes_read);
        }
    }

    shm_free(shm_id);
    return bytes_read;
}

int vfs_write(int fd, const void* buf, int count) {
    if (count == 0) return 0;
    if (fd < 0 || !buf || count < 0) return -1;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc((size_t)count,
                                        vfs_driver_pid, &shm_vaddr);
    if (!shm_id) return -1;

    memcpy(shm_vaddr, buf, (size_t)count);

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_WRITE;
    req.param2 = (uint64_t)fd;
    req.param3 = (uint64_t)count;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
    int bytes_written = res;
    if (res == VFS_ERR_OK) {
        bytes_written = (int)resp.param2;
        if (bytes_written < 0) bytes_written = 0;
        if (bytes_written > count) bytes_written = count;
    }

    shm_free(shm_id);
    return bytes_written;
}

int vfs_readdir(int fd, vfs_dirent_t* out_entries, int max_entries) {
    if (fd < 0 || !out_entries || max_entries <= 0) return 0;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    size_t size = (size_t)max_entries * sizeof(vfs_dirent_t);
    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(size, vfs_driver_pid, &shm_vaddr);
    if (!shm_id) return -1;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_LIST;
    req.param2 = (uint64_t)fd;
    req.param3 = (uint64_t)max_entries;
    *(uint64_t*)(req.data) = shm_id;

    int entries_read = 0;
    int res = aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
    if (res == VFS_ERR_OK) {
        entries_read = (int)resp.param2;
        if (entries_read < 0) entries_read = 0;
        if (entries_read > max_entries) entries_read = max_entries;
        if (entries_read > 0) {
            memcpy(out_entries, shm_vaddr,
                   (size_t)entries_read * sizeof(vfs_dirent_t));
        }
    } else {
        entries_read = res;
    }

    shm_free(shm_id);
    return entries_read;
}

int vfs_flock(int fd, vfs_lock_type_t lock_type) {
    if (fd < 0) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_FLOCK;
    req.param2 = (uint64_t)fd;
    req.param3 = (uint64_t)lock_type;

    return aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
}

int64_t vfs_seek(int fd, int64_t offset, vfs_seek_t whence) {
    if (fd < 0) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_SEEK;
    req.param2 = (uint64_t)fd;
    req.param3 = (uint64_t)whence;
    *(int64_t*)(req.data) = offset;

    int res = aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
    if (res == VFS_ERR_OK) {
        return *(int64_t*)(resp.data);
    }
    return res;
}

int vfs_stat(int fd, vfs_stat_info_t* out_stat) {
    if (fd < 0 || !out_stat) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(vfs_stat_info_t),
                                        vfs_driver_pid, &shm_vaddr);
    if (!shm_id) return VFS_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_STAT;
    req.param2 = (uint64_t)fd;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
    if (res == VFS_ERR_OK) {
        memcpy(out_stat, shm_vaddr, sizeof(vfs_stat_info_t));
    }

    shm_free(shm_id);
    return res;
}

fs_context_t vfs_register_fs(const char* name) {
    if (!name) return NULL;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return NULL;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_REGISTER_FS;
    strlcpy((char*)req.data, name, sizeof(req.data));

    if (aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp) == VFS_ERR_OK) {
        return (fs_context_t)resp.param2;
    }
    return NULL;
}

fs_instance_t vfs_mount_fs(fs_context_t context, const char* path) {
    if (!context || !path) return NULL;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return NULL;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_MOUNT_FS;
    req.param2 = (uint64_t)context;
    strlcpy((char*)req.data, path, sizeof(req.data));

    int res = aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
    if (res == VFS_ERR_OK) return (fs_instance_t)resp.param2;
    return NULL;
}

void vfs_mount_fs_async(void* context, const char* path) {
    if (!context || !path) return;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK) return;

    message_t req;
    memset(&req, 0, sizeof(req));

    req.type = MSG_TYPE_VFS;
    req.subtype = MSG_SUBTYPE_SEND;
    req.param1 = VFS_CMD_MOUNT_FS;
    req.param2 = (uint64_t)context;
    strlcpy((char*)req.data, path, sizeof(req.data));

    (void)ipc_send(vfs_driver_pid, &req);
}

int vfs_umount_fs(fs_instance_t fs_inst) {
    if (!fs_inst) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_UMOUNT_FS;
    req.param2 = (uint64_t)fs_inst;

    return aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
}

int vfs_block_read(block_dev_t* dev, uint64_t lba, uint64_t count,
                   uint32_t sector_size, void* buf) {
    if (!dev || !buf || count == 0 || sector_size == 0) return VFS_ERR_PERM;
    if (count > UINT64_MAX / sector_size) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    uint64_t size_bytes = count * sector_size;
    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc((size_t)size_bytes,
                                        vfs_driver_pid, &shm_vaddr);
    if (!shm_id) return VFS_ERR_UNKNOWN;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_BLOCK_READ;
    req.param2 = (uint64_t)dev;
    req.param3 = lba;
    *(uint64_t*)(req.data) = shm_id;
    *(uint64_t*)(req.data + sizeof(uint64_t)) = count;

    int res = aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
    if (res == VFS_ERR_OK) {
        memcpy(buf, shm_vaddr, (size_t)size_bytes);
    }

    shm_free(shm_id);
    return res;
}

int vfs_block_write(block_dev_t* dev, uint64_t lba, uint64_t count,
                    uint32_t sector_size, const void* buf) {
    if (!dev || !buf || count == 0 || sector_size == 0) return VFS_ERR_PERM;
    if (count > UINT64_MAX / sector_size) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    uint64_t size_bytes = count * sector_size;
    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc((size_t)size_bytes,
                                        vfs_driver_pid, &shm_vaddr);
    if (!shm_id) return VFS_ERR_UNKNOWN;

    memcpy(shm_vaddr, buf, (size_t)size_bytes);

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_BLOCK_WRITE;
    req.param2 = (uint64_t)dev;
    req.param3 = lba;
    *(uint64_t*)(req.data) = shm_id;
    *(uint64_t*)(req.data + sizeof(uint64_t)) = count;

    int res = aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);

    shm_free(shm_id);
    return res;
}

int vfs_unlinkat(int dir_fd, const char* name) {
    if (dir_fd < 0 || !name) return VFS_ERR_PERM;
    if (aos_rpc_ensure_pid(&vfs_driver_pid, DT_VFS) != DRV_ERR_OK)
        return VFS_ERR_NOCOMM;

    size_t len = strnlen(name, sizeof(((message_t*)0)->data));
    if (len >= sizeof(((message_t*)0)->data)) return VFS_ERR_PERM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_UNLINKAT;
    req.param2 = (uint64_t)dir_fd;
    memcpy(req.data, name, len + 1);

    return aos_rpc_call(vfs_driver_pid, MSG_TYPE_VFS, &req, &resp);
}

int vfs_unlink(const char* path) {
    if (!path) return VFS_ERR_PERM;

    char path_copy[256];
    if (strlcpy(path_copy, path, sizeof(path_copy)) >= sizeof(path_copy))
        return VFS_ERR_PERM; /* truncated path could target the wrong file */

    char* last_slash = strrchr(path_copy, '/');
    char* filename = NULL;
    char* dirname = NULL;

    if (last_slash) {
        *last_slash = '\0';
        filename = last_slash + 1;
        dirname = path_copy[0] == '\0' ? "/" : path_copy;
    } else {
        filename = path_copy;
        dirname = ".";
    }
    if (filename[0] == '\0') return VFS_ERR_PERM;

    int dir_fd = vfs_open(dirname, VFS_FREAD);
    if (dir_fd < 0) return dir_fd;

    int res = vfs_unlinkat(dir_fd, filename);
    vfs_close(dir_fd);
    return res;
}
