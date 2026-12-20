/*
 * trust.h — DT_TRUST module: client-side calls to the Trust driver.
 *
 * The module mirrors the auth module: <aos/driver.h> carries the DT_TRUST
 * driver type and the aos_driver_info_t ABI this module passes to the
 * driver; <src/aos_rpc.h> is the shared SHM/RPC helper layer; the command
 * and error codes below are native (trust_*) and never collide with
 * POSIX/C-standard names.
 */
#ifndef AOS_TRUST_H
#define AOS_TRUST_H

#include <stdint.h>

#include <aos/driver.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Result codes: 0 = check passed, 1 = check failed (denied).
 * Link/comms errors are reported at -256 or lower.
 */
#define TRUST_ERR_OK            0
#define TRUST_ERR_DENIED        1
#define TRUST_ERR_INVALID     -256
#define TRUST_ERR_NOCOMM      -257
#define TRUST_ERR_UNKNOWN     -258

typedef enum {
    TRUST_CMD_CHECK_START = 1,
} trust_cmd_t;

/* Initialise the DT_TRUST client: resolve (and cache) the driver PID. */
void trust_init(void);

/*
 * Check the start metadata of a driver against a known-good hash.
 * The aos_driver_info_t plus the 32-byte SHA-256 hash are passed through
 * SHM to the DT_TRUST driver, which reports 0 (trusted) or 1 (denied).
 *
 * Returns TRUST_ERR_OK (0) or TRUST_ERR_DENIED (1) on a valid reply,
 * TRUST_ERR_INVALID (-256) for bad arguments,
 * TRUST_ERR_NOCOMM (-257) when the driver is not registered yet and
 * TRUST_ERR_UNKNOWN (-258) for an internal failure.
 */
int trust_check_start(const uint8_t sha256[32], const aos_driver_info_t* info);

#ifdef __cplusplus
}
#endif
#endif /* AOS_TRUST_H */
