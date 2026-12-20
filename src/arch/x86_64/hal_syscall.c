/* x86_64 implementation of the low-level syscall() trampoline.
 *
 * This is the only piece of aoslib that must know how the kernel's
 * syscall ABI is entered (syscall instruction, %rax/%r10/%r8/%r9/%r10/
 * %r8/%r9/etc. register discipline). Keeping it here makes the
 * platform-independent wrappers in src/aos_syscalls.c free of arch
 * details.
 */
#include <stdint.h>

#include <aos/syscalls.h>

int64_t syscall(uint64_t nr, uint64_t arg1, uint64_t arg2, uint64_t arg3,
                uint64_t arg4, uint64_t arg5) {
    int64_t ret;

    asm volatile (
        "mov %5, %%r10\n\t"
        "mov %6, %%r8\n\t"
        "syscall"
        : "=a" (ret)
        : "a" (nr),
          "D" (arg1),
          "S" (arg2),
          "d" (arg3),
          "r" (arg4),
          "r" (arg5)
        : "rcx", "r11", "r10", "r8", "cc", "memory"
    );

    return ret;
}
