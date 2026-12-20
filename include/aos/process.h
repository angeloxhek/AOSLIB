#ifndef AOS_PROCESS_H
#define AOS_PROCESS_H

#include <stdint.h>
#include <stddef.h>
#include <aos/types.h>
#include <aos/auth.h>
#include <aos/shm.h>

#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    atid_t tid;
    apid_t parent_pid;
    thread_state_t  state;
    int      waiting_for_msg; 
    uint64_t wake_up_time;
} thread_info_user_t;

typedef struct {
    apid_t   pid;
    char     name[32];
    uintptr_t heap_limit;
    uint64_t threads_count;
    auth_id_t user;
    atid_t main_thread;
} proc_info_user_t;

typedef struct {
    void*       tcb_self;
    atid_t      tid;
    apid_t      pid;
    uint64_t    prng_p;
    uint64_t    prng_g;
    uint64_t    stack_canary;
	uint64_t    prng_w;
	uint64_t    prng_x;
    time_info_t startup_time;
} aos_tcb_t;
#if defined(__x86_64__) || defined(__i386__)
    #define AOS_GET_TCB() ((aos_tcb_t __seg_fs *)0)
#else
    #error "Unsupported architecture for AOS_GET_TCB()"
#endif
typedef struct {
    apid_t pid;
    volatile uint64_t pending_msgs; 
    time_info_t startup_time;
    char process_name[32];
    auth_id_t user;
	aos_shm_desc_t* shm_table;
    size_t shm_table_capacity;
} aos_peb_t;
#if defined(__LP64__) || defined(_WIN64) || defined(__x86_64__) || defined(__aarch64__)
#define PEB_VIRT_ADDR 0x00007FFFFE000000ULL
#else
#define PEB_VIRT_ADDR 0x7FFE0000UL
#endif
#define AOS_GET_PEB() ((aos_peb_t*)PEB_VIRT_ADDR)

#ifndef AOSKERNEL
int get_proc_info(apid_t pid, proc_info_user_t* out_info);
int get_thread_info(atid_t tid, thread_info_user_t* out_info);
int get_pid_list(apid_t* buff, size_t* count);
int get_tid_list(apid_t pid, atid_t* buff, size_t* count);
int get_time_info(time_info_t* info);
int set_thread_state(atid_t tid, thread_state_t state);

int sleep_while_zero(uint64_t (*func)(void*), void* arg, uint64_t timeout_ms, uint64_t* out_result);

/* Startup environment (envp kept in the process from _start). */
const char** aos_get_envp(void);
const char* aos_getenv(const char* name);
#endif
#ifdef __cplusplus
}
#endif
#endif /* AOS_PROCESS_H */