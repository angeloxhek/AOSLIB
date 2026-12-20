#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <aos/types.h>
#include <aos/process.h>

/*
 * _start — the userland entry point used by freshly spawned/exec'ed
 * processes (see the kernel's trampoline_enter_user frame layout).
 *
 * The startup information (argc/argv/envc/envp for apps, init_data/flags
 * for drivers) arrives through the startup_info_t pointer handed in RDI.
 * envp is stored in the process-local static table so that
 * aos_getenv()/aos_get_envp() can resolve it later; the kernel copies the
 * argv/envp strings into the child's own memory before the first
 * context switch, so the pointers are valid inside the process.
 */
__attribute__((weak)) int main(int argc, char** argv);
__attribute__((weak)) int driver_main(void* init_data, uint64_t flags);

static char** g_envp = NULL;

const char** aos_get_envp(void) {
    return (const char**)g_envp;
}

const char* aos_getenv(const char* name) {
    if (!name || !g_envp) return NULL;
    size_t len = strlen(name);
    for (char** p = g_envp; *p; p++) {
        if (strncmp(*p, name, len) == 0 && (*p)[len] == '=') {
            return (*p) + len + 1;
        }
    }
    return NULL;
}

__attribute__((noreturn)) void _start(startup_info_t* info) {
    int exit_code = STAT_NO_ENTRY;
    if (info) {
        if (info->type == STARTUP_DRIVERMAIN) {
            if (driver_main) {
                exit_code = driver_main(info->data.driver.init_data, info->data.driver.flags);
            }
        } else if (info->type == STARTUP_MAIN) {
            g_envp = info->data.main.envp;
            if (main) {
                exit_code = main(info->data.main.argc, info->data.main.argv);
            }
        }
    } else {
        if (driver_main) {
            exit_code = driver_main(0, 0);
        } else if (main) {
            exit_code = main(0, 0);
        }
    }
    exit(exit_code);
    unreach();
}
