/* x86_64 implementation of the aoslib hardware abstraction layer.
 *
 * Port I/O, MMIO accessors, barriers, CPU hints, timers and the I/O
 * copy paths. All functions are declared in <aos/hal.h>.
 */
#include <stdint.h>
#include <stddef.h>

#include <aos/hal.h>

/* ------------------------------------------------------------------ */
/* Port I/O                                                            */
/* ------------------------------------------------------------------ */

void hal_outb(uint16_t port, uint8_t val) {
    __asm__ volatile ( "outb %b0, %w1" : : "a" (val), "Nd" (port) : "memory" );
}

uint8_t hal_inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ( "inb %w1, %b0" : "=a" (ret) : "Nd" (port) : "memory" );
    return ret;
}

uint16_t hal_inw(uint16_t port) {
    uint16_t ret;
    __asm__ volatile ( "inw %w1, %w0" : "=a" (ret) : "Nd" (port) : "memory" );
    return ret;
}

void hal_outw(uint16_t port, uint16_t val) {
    __asm__ volatile ( "outw %w0, %w1" : : "a" (val), "Nd" (port) : "memory" );
}

uint32_t hal_inl(uint16_t port) {
    uint32_t ret;
    __asm__ volatile ( "inl %w1, %k0" : "=a" (ret) : "Nd" (port) : "memory" );
    return ret;
}

void hal_outl(uint16_t port, uint32_t val) {
    __asm__ volatile ( "outl %k0, %w1" : : "a" (val), "Nd" (port) : "memory" );
}

void hal_insw(uint16_t port, void* addr, uint32_t count) {
    __asm__ volatile ( "cld; rep insw"
                       : "+D" (addr), "+c" (count)
                       : "d" (port) : "memory" );
}

void hal_outsw(uint16_t port, const void* addr, uint32_t count) {
    __asm__ volatile ( "cld; rep outsw"
                       : "+S" (addr), "+c" (count)
                       : "d" (port) : "memory" );
}

void hal_insl(uint16_t port, void* addr, uint32_t count) {
    __asm__ volatile ( "cld; rep insl"
                       : "+D" (addr), "+c" (count)
                       : "d" (port) : "memory" );
}

void hal_outsl(uint16_t port, const void* addr, uint32_t count) {
    __asm__ volatile ( "cld; rep outsl"
                       : "+S" (addr), "+c" (count)
                       : "d" (port) : "memory" );
}

void hal_io_wait(void) {
    /* Drain posted port-I/O writes by issuing a port read: the read is
     * forced to wait for all preceding writes of the same port class to
     * be posted, so the caller can safely proceed. 0x80 is the legacy
     * CMOS/RTC data port, present on every PC-compatible machine as an
     * ISA port, so the read is always well-defined. */
    uint8_t ignored;
    __asm__ volatile ( "inb %w1, %b0" : "=a" (ignored) : "Nd" (0x80) : "memory" );
}

/* ------------------------------------------------------------------ */
/* MMIO                                                                */
/* ------------------------------------------------------------------ */

int hal_mmio_map(uint64_t phys_addr, size_t size, void** out_vaddr) {
    uint64_t vaddr = 0;

    if (!out_vaddr || size == 0) return SYS_RES_INVALID;

    int ret = sysmap_phys(phys_addr, (uint64_t)size, &vaddr);
    if (ret != SYS_RES_OK) return ret;

    *out_vaddr = (void*)(uintptr_t)vaddr;
    return SYS_RES_OK;
}

uint8_t hal_mmio_read8(const volatile void* addr) {
    hal_compiler_barrier();
    uint8_t value = *(const volatile uint8_t*)addr;
    hal_rmb();
    return value;
}

uint16_t hal_mmio_read16(const volatile void* addr) {
    hal_compiler_barrier();
    uint16_t value = *(const volatile uint16_t*)addr;
    hal_rmb();
    return value;
}

uint32_t hal_mmio_read32(const volatile void* addr) {
    hal_compiler_barrier();
    uint32_t value = *(const volatile uint32_t*)addr;
    hal_rmb();
    return value;
}

uint64_t hal_mmio_read64(const volatile void* addr) {
    hal_compiler_barrier();
    uint64_t value = *(const volatile uint64_t*)addr;
    hal_rmb();
    return value;
}

void hal_mmio_write8(volatile void* addr, uint8_t value) {
    hal_wmb();
    *(volatile uint8_t*)addr = value;
}

void hal_mmio_write16(volatile void* addr, uint16_t value) {
    hal_wmb();
    *(volatile uint16_t*)addr = value;
}

void hal_mmio_write32(volatile void* addr, uint32_t value) {
    hal_wmb();
    *(volatile uint32_t*)addr = value;
}

void hal_mmio_write64(volatile void* addr, uint64_t value) {
    hal_wmb();
    *(volatile uint64_t*)addr = value;
}

/* ------------------------------------------------------------------ */
/* Barriers, CPU hints, timers                                         */
/* ------------------------------------------------------------------ */

void hal_mb(void) {
    __asm__ volatile ( "mfence" ::: "memory" );
}

void hal_rmb(void) {
    __asm__ volatile ( "lfence" ::: "memory" );
}

void hal_wmb(void) {
    __asm__ volatile ( "sfence" ::: "memory" );
}

void hal_compiler_barrier(void) {
    __asm__ volatile ( "" ::: "memory" );
}

void hal_cpu_relax(void) {
    __asm__ volatile ( "pause" ::: "memory" );
}

uint64_t hal_read_timestamp(void) {
    /* Raw TSC ticks: monotonic-ish but unserialized and uncalibrated.
     * Callers that need nanoseconds must calibrate against their own
     * reference. (On MMIO-only architectures this returns 0.) */
    uint32_t lo, hi;
    __asm__ volatile ( "rdtsc" : "=a" (lo), "=d" (hi) :: "memory" );
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

/* ------------------------------------------------------------------ */
/* I/O copy paths                                                      */
/* ------------------------------------------------------------------ */

__attribute__((target("sse,sse2")))
void hal_memcpy_toio_aligned(void* dest, const void* src, size_t bytes) {
    uint8_t* d = (uint8_t*)dest;
    const uint8_t* s = (const uint8_t*)src;

    if (!d || !s || bytes == 0) return;

    /* Peel leading bytes until dest is 16-byte aligned: movntps requires
     * the destination to be 16-byte aligned, otherwise it raises #GP. */
    while (bytes > 0 && (((uintptr_t)d) & 0xF) != 0) {
        *d++ = *s++;
        bytes--;
    }

    while (bytes >= 64) {
        __asm__ volatile (
            "movups 0(%1), %%xmm0\n"
            "movups 16(%1), %%xmm1\n"
            "movups 32(%1), %%xmm2\n"
            "movups 48(%1), %%xmm3\n"
            "movntps %%xmm0, 0(%0)\n"
            "movntps %%xmm1, 16(%0)\n"
            "movntps %%xmm2, 32(%0)\n"
            "movntps %%xmm3, 48(%0)\n"
            :
            : "r" (d), "r" (s)
            : "xmm0", "xmm1", "xmm2", "xmm3", "memory"
        );
        d += 64;
        s += 64;
        bytes -= 64;
    }

    while (bytes >= 16) {
        __asm__ volatile (
            "movups (%1), %%xmm0\n"
            "movntps %%xmm0, (%0)\n"
            : "+r" (d), "+r" (s)
            : : "xmm0", "memory"
        );
        d += 16;
        s += 16;
        bytes -= 16;
    }

    while (bytes--) {
        *d++ = *s++;
    }

    __asm__ volatile ("sfence" ::: "memory");
}

__attribute__((target("sse,sse2")))
void hal_memcpy_toio(void* dest, const void* src, size_t bytes) {
    uint8_t* d = (uint8_t*)dest;
    const uint8_t* s = (const uint8_t*)src;

    if (!d || !s || bytes == 0) return;

    while (bytes >= 64) {
        __asm__ volatile (
            "movups 0(%1),  %%xmm0\n"
            "movups 16(%1), %%xmm1\n"
            "movups 32(%1), %%xmm2\n"
            "movups 48(%1), %%xmm3\n"
            "movups %%xmm0, 0(%0)\n"
            "movups %%xmm1, 16(%0)\n"
            "movups %%xmm2, 32(%0)\n"
            "movups %%xmm3, 48(%0)\n"
            :
            : "r" (d), "r" (s)
            : "xmm0", "xmm1", "xmm2", "xmm3", "memory"
        );
        d += 64;
        s += 64;
        bytes -= 64;
    }

    while (bytes >= 16) {
        __asm__ volatile (
            "movups (%1), %%xmm0\n"
            "movups %%xmm0, (%0)\n"
            :
            : "r" (d), "r" (s)
            : "xmm0", "memory"
        );
        d += 16;
        s += 16;
        bytes -= 16;
    }

    while (bytes--) {
        *d++ = *s++;
    }
}
