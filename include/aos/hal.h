/* aoslib hardware abstraction layer
 * ====================================================================
 *
 * Hardware access primitives used by aoslib drivers and services.
 * Every function here is named with the "hal_" prefix so it can never
 * collide with existing POSIX / glibc entry points (e.g. the very real
 * `memcpy` family) or with kernel-local names.
 *
 * Layers:
 *   - Port I/O         (x86_64: arch/x86_64/hal_asmlib.c; other archs:
 *                        safe stubs)
 *   - MMIO             (hal_mmio_map + typed barrier-protected accessors)
 *   - Barriers / CPU hints / timers
 *   - I/O copy paths   (hal_memcpy_toio family)
 *
 * This header is included by <aos/driver.h>, so drivers that include
 * <aos/driver.h> get the whole HAL for free (backward compatible).
 */
#ifndef AOS_HAL_H
#define AOS_HAL_H

#include <stdint.h>
#include <stddef.h>

#include <aos/types.h>
#include <aos/syscalls.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Port I/O (x86_64 polling access to ISA/legacy I/O ports)            */
/*                                                                     */
/* Note: on MMIO-only architectures these are safe stubs (no-op / zero */
/* results). Drivers must not depend on them for control-flow on      */
/* architectures that do not implement the port space.                 */
/* ------------------------------------------------------------------ */

void hal_outb(uint16_t port, uint8_t val);
uint8_t hal_inb(uint16_t port);
void hal_outw(uint16_t port, uint16_t val);
uint16_t hal_inw(uint16_t port);
void hal_outl(uint16_t port, uint32_t val);
uint32_t hal_inl(uint16_t port);

/* Block-style port I/O: count words/dwords. */
void hal_insw(uint16_t port, void* addr, uint32_t count);
void hal_outsw(uint16_t port, const void* addr, uint32_t count);
void hal_insl(uint16_t port, void* addr, uint32_t count);
void hal_outsl(uint16_t port, const void* addr, uint32_t count);

/* Wait for pending port-I/O writes to be posted (drains the posted */
/* write buffer with a port read). Safe to call on any MMIO-only arch. */
void hal_io_wait(void);

/* ------------------------------------------------------------------ */
/* MMIO                                                                */
/* ------------------------------------------------------------------ */

/* Map a physical MMIO region and return it in host virtual address.
 * Wraps the kernel sysmap_phys() helper with parameter validation.
 * Returns SYS_RES_OK on success, a negative SYS_RES_* code otherwise.
 * On architectures without a physical-mapping syscall this will always */
/* return SYS_RES_INVALID. */
int hal_mmio_map(uintptr_t phys_addr, size_t size, void** out_vaddr);

/* Typed, barrier-protected MMIO register accessors.
 * Both the compiler barrier (against reordering by the compiler) and a */
/* CPU barrier (against reordering by the CPU) protect every access. */
uint8_t  hal_mmio_read8(const volatile void* addr);
uint16_t hal_mmio_read16(const volatile void* addr);
uint32_t hal_mmio_read32(const volatile void* addr);
uint64_t hal_mmio_read64(const volatile void* addr);
void hal_mmio_write8(volatile void* addr, uint8_t value);
void hal_mmio_write16(volatile void* addr, uint16_t value);
void hal_mmio_write32(volatile void* addr, uint32_t value);
void hal_mmio_write64(volatile void* addr, uint64_t value);

/* ------------------------------------------------------------------ */
/* Barriers, CPU hints, timers                                        */
/* ------------------------------------------------------------------ */

/* Full memory barrier. */
void hal_mb(void);
/* Load barrier: keep subsequent loads from being observed before the */
/* previous ones. */
void hal_rmb(void);
/* Store barrier: keep subsequent stores from being observed before the */
/* previous ones. */
void hal_wmb(void);
/* Compiler-only barrier (reorder the compiler, not the CPU). */
void hal_compiler_barrier(void);

/* Short latency/tight-spin hint (e.g. `pause` on x86_64). */
void hal_cpu_relax(void);

/* Raw timestamp: monotonic-ish clock ticks from the platform timer.   */
/* x86_64: rdtsc (unserialized, uncalibrated — frequency is driver-    */
/* specific). Returns 0 on architectures without a timestamp source.   */
uint64_t hal_read_timestamp(void);

/* ------------------------------------------------------------------ */
/* I/O copy paths                                                      */
/* ------------------------------------------------------------------ */

/* Copy src -> dest through the CPU cache (safe for any address, */
/* normal RAM or MMIO). */
void hal_memcpy_toio(void* dest, const void* src, size_t bytes);

/* Copy src -> dest for MMIO-performing memory, using aligned non-    */
/* temporal (movntps) stores for the bulk of the copy. dest and src   */
/* may be freely misaligned: dest is peeled to a 16-byte boundary     */
/* byte-wise before the bulk loop, so the movntps fast path is always */
/* legal. A sfence is issued at the end so the posted stores become   */
/* visible to the device before this function returns. */
void hal_memcpy_toio_aligned(void* dest, const void* src, size_t bytes);

#ifdef __cplusplus
}
#endif
#endif /* AOS_HAL_H */
