#include <string.h>
#include <aos/types.h>
#include <aos/syscalls.h>
#include <aos/driver.h>
#include <aos/ipc.h>
#include <aos/shm.h>
#include <aos/pci.h>
#include "aos_rpc.h"

static apid_t pci_driver_pid = 0;

int pci_find_device(uint8_t class_code, uint8_t subclass,
                    pci_device_info_t* out_info) {
    if (!out_info) return PCI_ERR_NOTFOUND;
    if (aos_rpc_ensure_pid(&pci_driver_pid, DT_PCI) != DRV_ERR_OK)
        return PCI_ERR_NOCOMM;

    void* shm_vaddr = NULL;
    uint64_t shm_id = aos_rpc_shm_alloc(sizeof(pci_device_info_t),
                                        pci_driver_pid, &shm_vaddr);
    if (!shm_id) return PCI_ERR_NOTFOUND;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = PCI_CMD_FIND_DEVICE;
    req.param2 = class_code;
    req.param3 = subclass;
    *(uint64_t*)(req.data) = shm_id;

    int res = aos_rpc_call(pci_driver_pid, MSG_TYPE_PCI, &req, &resp);
    if (res == PCI_ERR_OK) {
        memcpy(out_info, shm_vaddr, sizeof(pci_device_info_t));
    }

    shm_free(shm_id);
    return res;
}

uint32_t pci_read_config(uint8_t bus, uint8_t slot, uint8_t func,
                         uint8_t offset) {
    if (aos_rpc_ensure_pid(&pci_driver_pid, DT_PCI) != DRV_ERR_OK)
        return 0xFFFFFFFF;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = PCI_CMD_READ_CONFIG;
    req.param2 = ((uint64_t)bus << 16) | ((uint64_t)slot << 8) | func;
    req.param3 = offset;

    int res = aos_rpc_call(pci_driver_pid, MSG_TYPE_PCI, &req, &resp);
    if (res == PCI_ERR_OK) {
        return (uint32_t)resp.param2;
    }
    return 0xFFFFFFFF;
}

void pci_write_config(uint8_t bus, uint8_t slot, uint8_t func,
                      uint8_t offset, uint32_t value) {
    if (aos_rpc_ensure_pid(&pci_driver_pid, DT_PCI) != DRV_ERR_OK) return;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = PCI_CMD_WRITE_CONFIG;
    req.param2 = ((uint64_t)bus << 16) | ((uint64_t)slot << 8) | func;
    req.param3 = offset;
    *(uint32_t*)(req.data) = value;

    (void)aos_rpc_call(pci_driver_pid, MSG_TYPE_PCI, &req, &resp);
}
