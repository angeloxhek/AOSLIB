#include <string.h>
#include <aos/types.h>
#include <aos/driver.h>
#include <aos/ipc.h>
#include <aos/input.h>
#include "aos_rpc.h"

static apid_t input_driver_pid = 0;

void input_init(void) {
    (void)aos_rpc_ensure_pid(&input_driver_pid, DT_INPUT);
}

int input_subscribe(void) {
    if (aos_rpc_ensure_pid(&input_driver_pid, DT_INPUT) != DRV_ERR_OK)
        return INPUT_ERR_NOCOMM;

    message_t req;
    message_t resp;
    memset(&req, 0, sizeof(req));
    memset(&resp, 0, sizeof(resp));

    req.subtype = MSG_SUBTYPE_QUERY;
    req.param1 = INPUT_CMD_SUBSCRIBE;

    return aos_rpc_call(input_driver_pid, MSG_TYPE_INPUT, &req, &resp);
}
