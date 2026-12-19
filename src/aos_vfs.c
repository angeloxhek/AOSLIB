#include <stdint.h>
#include <string.h>
#include <aos/types.h>
#include <aos/syscalls.h>
#include <aos/driver.h>
#include <aos/ipc.h>
#include <aos/shm.h>
#include <aos/vfs.h>

static apid_t vfs_driver_pid = 0;

#define ensure_vfs_init() { if (vfs_driver_pid == 0) vfs_driver_pid = get_driver_pid(DT_VFS); }

void vfs_init() {
    ensure_vfs_init();
}

static int vfs_rpc_call(message_t* req, message_t* resp_out) {
    ensure_vfs_init();

    req->type = MSG_TYPE_VFS;

    int64_t id = ipc_send(vfs_driver_pid, req);
	
	if (id < 0) return id;

    ipc_recv_ex(
        vfs_driver_pid,
        MSG_TYPE_VFS,
        MSG_SUBTYPE_NONE,
        (uint64_t)id,
        MSG_FLAG_NONE,
        resp_out
    );

    return resp_out->param1;
}

int vfs_open(const char* path, uint32_t flags) {
    if (!path) return -1;
	
	ensure_vfs_init();
	
	int len = strlen(path);
    if (len >= 64) return -1;
	
    message_t req;
    message_t resp;
	
	memset(&req, 0, sizeof(message_t));
	memset(&resp, 0, sizeof(message_t));

	req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_OPEN;
	req.param2 = flags;
    memcpy(req.data, path, len + 1);

    if (vfs_rpc_call(&req, &resp) == VFS_ERR_OK) {
        return (int)resp.param2; // fd
    }
    
    return (int)resp.param1;
}

int vfs_openat(int dir_fd, const char* name, uint32_t flags) {
    if (dir_fd < 0 || !name) return -1;
	
	ensure_vfs_init();
    
    int len = strlen(name);
    if (len >= 64) return -1; 
    
    message_t req;
    message_t resp;
	
	memset(&req, 0, sizeof(message_t));
	memset(&resp, 0, sizeof(message_t));

	req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_OPENAT;
	req.param2 = flags;
    req.param3 = dir_fd;
    memcpy(req.data, name, len + 1);

    if (vfs_rpc_call(&req, &resp) == VFS_ERR_OK) {
        return (int)resp.param2; // fd
    }
    
    return (int)resp.param1;
}

int vfs_close(int fd) {
    if (fd < 0) return -1;
	
	ensure_vfs_init();

    message_t req;
    message_t resp;
	
	memset(&req, 0, sizeof(message_t));
	memset(&resp, 0, sizeof(message_t));

	req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_CLOSE;
    req.param2 = fd;
	
    return vfs_rpc_call(&req, &resp);
}

int vfs_read(int fd, void* buf, int count) {
    if (fd < 0 || !buf || count == 0) return 0;
    
    ensure_vfs_init();

    void* shm_vaddr = 0;
    uint64_t shm_id = shm_alloc((uint64_t)count, &shm_vaddr);
    if (!shm_id) return -1;

    shm_allow(shm_id, vfs_driver_pid);

    message_t req;
    message_t resp;
	
    memset(&req, 0, sizeof(message_t));
	memset(&resp, 0, sizeof(message_t));
	
	req.subtype = MSG_SUBTYPE_PING;
    req.param1 = VFS_CMD_READ;
    req.param2 = fd;
    req.param3 = count;
    
    *(uint64_t*)(req.data) = shm_id;
	
    int bytes_read = vfs_rpc_call(&req, &resp);

    if (bytes_read == VFS_ERR_OK) {
        bytes_read = (int)resp.param2;
        
        if (bytes_read > 0) {
            memcpy(buf, shm_vaddr, bytes_read);
        }
    }

    shm_free(shm_id);

    return bytes_read;
}

int vfs_write(int fd, const void* buf, int count) {
    if (fd < 0 || !buf || count == 0) return 0;

    ensure_vfs_init();

    void* shm_vaddr = 0;
    uint64_t shm_id = shm_alloc((uint64_t)count, &shm_vaddr);
    if (!shm_id) return -1;

    memcpy(shm_vaddr, buf, count);

    shm_allow(shm_id, vfs_driver_pid);

    message_t req;
    message_t resp;
    
	memset(&req, 0, sizeof(message_t));
	memset(&resp, 0, sizeof(message_t));

	req.subtype = MSG_SUBTYPE_PING;
    req.param1 = VFS_CMD_WRITE;
    req.param2 = fd;
    req.param3 = count;
    *(uint64_t*)(req.data) = shm_id;

    int bytes_written = vfs_rpc_call(&req, &resp);

    if (bytes_written == VFS_ERR_OK) {
        bytes_written = (int)resp.param2;
    }
    
    shm_free(shm_id);

    return bytes_written;
}

int vfs_readdir(int fd, vfs_dirent_t* out_entries, int max_entries) {
    if (fd < 0 || !out_entries || max_entries <= 0) return 0;
    
    ensure_vfs_init();

    void* shm_vaddr = 0;
    uint64_t size = max_entries * sizeof(vfs_dirent_t);
    uint64_t shm_id = shm_alloc(size, &shm_vaddr);
    if (!shm_id) return -1;

    shm_allow(shm_id, vfs_driver_pid);

    message_t req;
    message_t resp;
    
	memset(&req, 0, sizeof(message_t));
	memset(&resp, 0, sizeof(message_t));

	req.subtype = MSG_SUBTYPE_PING;
    req.param1 = VFS_CMD_LIST;
    req.param2 = fd;
    req.param3 = max_entries;
    *(uint64_t*)(req.data) = shm_id;

    int entries_read = 0;

    if (vfs_rpc_call(&req, &resp) == VFS_ERR_OK) {
        entries_read = (int)resp.param2;
        
        if (entries_read > 0) {
            memcpy(out_entries, shm_vaddr, entries_read * sizeof(vfs_dirent_t));
        }
    } else {
        entries_read = (int)resp.param1;
    }

    shm_free(shm_id);

    return entries_read;
}

int vfs_flock(int fd, vfs_lock_type_t lock_type) {
    if (fd < 0) return -1;

    ensure_vfs_init();

    message_t req;
    message_t resp;
    
	memset(&req, 0, sizeof(message_t));
	memset(&resp, 0, sizeof(message_t));

	req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_FLOCK;
    req.param2 = fd;
    req.param3 = lock_type;

    return vfs_rpc_call(&req, &resp);
}

int64_t vfs_seek(int fd, int64_t offset, vfs_seek_t whence) {
    if (fd < 0) return -1;

    ensure_vfs_init();

    message_t req;
    message_t resp;
    
	memset(&req, 0, sizeof(message_t));
	memset(&resp, 0, sizeof(message_t));

	req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_SEEK;
    req.param2 = fd;
    req.param3 = whence;
    
    *(int64_t*)(req.data) = offset;

	int res = vfs_rpc_call(&req, &resp);
    if (res == VFS_ERR_OK) {
        return *(int64_t*)(resp.data);
    }
    
    return res;
}

int vfs_stat(int fd, vfs_stat_info_t* out_stat) {
    if (fd < 0 || !out_stat) return -1;

    ensure_vfs_init();

    void* shm_vaddr = 0;
    uint64_t shm_id = shm_alloc(sizeof(vfs_stat_info_t), &shm_vaddr);
    if (!shm_id) return -1;

    shm_allow(shm_id, vfs_driver_pid);

    message_t req;
    message_t resp;
    
	memset(&req, 0, sizeof(message_t));
	memset(&resp, 0, sizeof(message_t));

	req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_STAT;
    req.param2 = fd;
    *(uint64_t*)(req.data) = shm_id;

    int res = vfs_rpc_call(&req, &resp);
    if (res == VFS_ERR_OK) {
        memcpy(out_stat, shm_vaddr, sizeof(vfs_stat_info_t));
    }

    shm_free(shm_id);
    return res;
}

fs_context_t vfs_register_fs(const char* name) {
    if (!name) return NULL;
    ensure_vfs_init();

    message_t req, resp;
    memset(&req, 0, sizeof(message_t));
    memset(&resp, 0, sizeof(message_t));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_REGISTER_FS;
    strlcpy((char*)req.data, name, 64);

    if (vfs_rpc_call(&req, &resp) == VFS_ERR_OK) {
        return (fs_context_t)resp.param2;
    }
    return NULL;
}

fs_instance_t vfs_mount_fs(fs_context_t context, const char* path) {
    if (!context || !path) return NULL;
    ensure_vfs_init();

    message_t req, resp;
    memset(&req, 0, sizeof(message_t));
    memset(&resp, 0, sizeof(message_t));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_MOUNT_FS;
    req.param2 = (uint64_t)context;
    strlcpy((char*)req.data, path, 64);

	int res = vfs_rpc_call(&req, &resp);
	if (res == VFS_ERR_OK) return (fs_instance_t)resp.param2;
    return NULL;
}

void vfs_mount_fs_async(void* context, const char* path) {
    if (!context || !path) return;
    ensure_vfs_init();

    message_t req;
    memset(&req, 0, sizeof(message_t));

    req.type = MSG_TYPE_VFS;
    req.subtype = MSG_SUBTYPE_SEND;
    req.param1 = VFS_CMD_MOUNT_FS;
    req.param2 = (uint64_t)context;
    strlcpy((char*)req.data, path, 64);

    ipc_send(vfs_driver_pid, &req);
}

int vfs_umount_fs(fs_instance_t fs_inst) {
    if (!fs_inst) return -1;
    ensure_vfs_init();

    message_t req, resp;
    memset(&req, 0, sizeof(message_t));
    memset(&resp, 0, sizeof(message_t));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_UMOUNT_FS;
    req.param2 = (uint64_t)fs_inst;

    return vfs_rpc_call(&req, &resp);
}

int vfs_block_read(block_dev_t* dev, uint64_t lba, uint64_t count, uint32_t sector_size, void* buf) {
    if (!dev || !buf || count == 0 || sector_size == 0) return -1;
    ensure_vfs_init();

    uint64_t size_bytes = count * sector_size;
    void* shm_vaddr = 0;
    uint64_t shm_id = shm_alloc(size_bytes, &shm_vaddr);
    if (!shm_id) return -1;

    shm_allow(shm_id, vfs_driver_pid);

    message_t req, resp;
    memset(&req, 0, sizeof(message_t));
    memset(&resp, 0, sizeof(message_t));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_BLOCK_READ;
    req.param2 = (uint64_t)dev;
    req.param3 = lba;
    
    *(uint64_t*)(req.data) = shm_id;
    *(uint64_t*)(req.data + sizeof(uint64_t)) = count;

    int res = vfs_rpc_call(&req, &resp);

    if (res == VFS_ERR_OK) {
        memcpy(buf, shm_vaddr, size_bytes);
    }

    shm_free(shm_id);
    return res;
}

int vfs_block_write(block_dev_t* dev, uint64_t lba, uint64_t count, uint32_t sector_size, const void* buf) {
    if (!dev || !buf || count == 0 || sector_size == 0) return -1;
    ensure_vfs_init();

    uint64_t size_bytes = count * sector_size;
    void* shm_vaddr = 0;
    uint64_t shm_id = shm_alloc(size_bytes, &shm_vaddr);
    if (!shm_id) return -1;

    memcpy(shm_vaddr, buf, size_bytes);
    shm_allow(shm_id, vfs_driver_pid);

    message_t req, resp;
    memset(&req, 0, sizeof(message_t));
    memset(&resp, 0, sizeof(message_t));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_BLOCK_WRITE;
    req.param2 = (uint64_t)dev;
    req.param3 = lba;
    
    *(uint64_t*)(req.data) = shm_id;
    *(uint64_t*)(req.data + sizeof(uint64_t)) = count;

    int res = vfs_rpc_call(&req, &resp);

    shm_free(shm_id);
    return res;
}

int vfs_unlinkat(int dir_fd, const char* name) {
    if (dir_fd < 0 || !name) return -1;
    ensure_vfs_init();
    
    int len = strlen(name);
    if (len >= 64) return -1;
    
    message_t req, resp;
    memset(&req, 0, sizeof(message_t));
    memset(&resp, 0, sizeof(message_t));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = VFS_CMD_UNLINKAT;
    req.param2 = dir_fd;
    memcpy(req.data, name, len + 1);

    return vfs_rpc_call(&req, &resp);
}

int vfs_unlink(const char* path) {
    if (!path) return -1;
    
    char path_copy[256];
    strlcpy(path_copy, path, 256);
    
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
    
    int dir_fd = vfs_open(dirname, VFS_FREAD);
    if (dir_fd < 0) return -1;
    
    int res = vfs_unlinkat(dir_fd, filename);
    
    vfs_close(dir_fd);
    return res;
}