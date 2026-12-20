/* Host-side tests for the aoslib hardware abstraction layer.
 *
 * Native x86_64 code from src/arch/x86_64/hal_asmlib.c is compiled
 * freestanding (the same way the OS image builds it) and exercised
 * against host memory. Anything that talks to real hardware is
 * deliberately NOT tested here (inb/outb and the I/O-port family
 * fault in user mode): MMIO typed accessors, barriers, timers, the
 * MMIO-map wrapper and the I/O copy paths are covered instead.
 */
#include "test_framework.h"

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include <aos/hal.h>

/* ------------------------------------------------------------------ */
/* sysmap_phys mock (identity mapping, controllable failure)          */
/* ------------------------------------------------------------------ */

static int g_mmfail = 0;

int sysmap_phys(uint64_t phys_addr, uint64_t size_bytes, uint64_t* out_vaddr) {
    (void)size_bytes;
    if (g_mmfail) return SYS_RES_KERNEL_ERR;
    if (!out_vaddr) return SYS_RES_INVALID;
    *out_vaddr = phys_addr;
    return SYS_RES_OK;
}

static int failures = 0;

/* ------------------------------------------------------------------ */
/* MMIO map                                                            */
/* ------------------------------------------------------------------ */

static int test_mmio_map(void) {
    void* vaddr = NULL;

    /* size 0 is rejected */
    CHECK_EQ(hal_mmio_map(0x1A000000ULL, 0, &vaddr), SYS_RES_INVALID);

    /* NULL out pointer is rejected */
    CHECK_EQ(hal_mmio_map(0x1A000000ULL, 4096, NULL), SYS_RES_INVALID);

    /* kernel mapping failure is propagated */
    g_mmfail = 1;
    CHECK_EQ(hal_mmio_map(0x1A000000ULL, 4096, &vaddr), SYS_RES_KERNEL_ERR);
    g_mmfail = 0;

    /* success: pointer is written, vaddr is the kernel-returned value */
    vaddr = NULL;
    CHECK_EQ(hal_mmio_map(0x1A000000ULL, 4096, &vaddr), SYS_RES_OK);
    CHECK_EQ((uintptr_t)vaddr, (uintptr_t)0x1A000000ULL);

    return 0;
}

/* ------------------------------------------------------------------ */
/* MMIO typed accessors                                                */
/* ------------------------------------------------------------------ */

static int test_mmio_accessors(void) {
    uint8_t  u8  = 0xAB;
    uint16_t u16 = 0xBEEF;
    uint32_t u32 = 0xDEADBEEF;
    uint64_t u64 = 0x1122334455667788ULL;

    hal_mmio_write8(&u8, 0x5A);
    CHECK_EQ((uint32_t)u8, 0x5A);

    hal_mmio_write16(&u16, 0x1234);
    CHECK_EQ((uint32_t)u16, 0x1234);

    hal_mmio_write32(&u32, 0xCAFEBABE);
    CHECK_EQ((uint64_t)u32, 0xCAFEBABE);

    hal_mmio_write64(&u64, 0x0123456789ABCDEFULL);
    CHECK_EQ((uint64_t)u64, 0x0123456789ABCDEFULL);

    /* read-back through the accessor for each width */
    hal_mmio_write8(&u8, 0x77);
    CHECK_EQ((uint32_t)hal_mmio_read8(&u8), 0x77);
    hal_mmio_write16(&u16, 0x1337);
    CHECK_EQ((uint32_t)hal_mmio_read16(&u16), 0x1337);
    hal_mmio_write32(&u32, 0xCAFE);
    CHECK_EQ((uint64_t)hal_mmio_read32(&u32), 0xCAFE);
    hal_mmio_write64(&u64, 0xF00DFACEULL);
    CHECK_EQ((uint64_t)hal_mmio_read64(&u64), 0xF00DFACEULL);

    return 0;
}

/* ------------------------------------------------------------------ */
/* barriers / cpu hints / timers                                       */
/* ------------------------------------------------------------------ */

static int test_barriers_and_timers(void) {
    hal_compiler_barrier();
    hal_mb();
    hal_rmb();
    hal_wmb();
    hal_cpu_relax();

    /* Raw TSC ticks are monotonic on a single core; two back-to-back */
    /* reads must not go backwards. */
    uint64_t t1 = hal_read_timestamp();
    uint64_t t2 = hal_read_timestamp();
    CHECK(t2 >= t1);

    return 0;
}

/* ------------------------------------------------------------------ */
/* hal_memcpy_toio                                                     */
/* ------------------------------------------------------------------ */

static int test_memcpy_toio(void) {
    uint8_t src[1 << 10];
    uint8_t dst[1 << 10];
    size_t size;
    uint32_t i;

    for (i = 0; i < sizeof(src); i++)
        src[i] = (uint8_t)(i * 7u);

    /* Every size 1..sizeof(src) — exercises the three copy paths and */
    /* the partials around the 16/64 boundaries. */
    for (size = 1; size <= sizeof(src); size++) {
        memset(dst, 0, sizeof(dst));
        hal_memcpy_toio(dst, src, size);
        CHECK(memcmp(dst, src, size) == 0);
    }

    return 0;
}

/* ------------------------------------------------------------------ */
/* hal_memcpy_toio_aligned — regression: misaligned dest must still    */
/* be copied byte-exactly (movntps requires 16-byte-aligned dest)     */
/* ------------------------------------------------------------------ */

static int test_memcpy_toio_aligned(void) {
    uint8_t backing[128 + 4];
    uint8_t src[128];
    static const int sizes[] = { 1, 3, 7, 15, 16, 17, 31, 32, 63, 64, 65, 100, 127, 128 };
    static const int offsets[] = { 0, 1, 2, 3 };
    size_t si, oi;
    uint32_t i;

    for (i = 0; i < sizeof(src); i++)
        src[i] = (uint8_t)((i * 3u) ^ 0x5A);

    for (oi = 0; oi < sizeof(offsets) / sizeof(offsets[0]); oi++) {
        int off = offsets[oi];
        for (si = 0; si < sizeof(sizes) / sizeof(sizes[0]); si++) {
            int s = sizes[si];
            memset(backing, 0, sizeof(backing));
            uint8_t* dest = &backing[off];
            if (dest + s > &backing[sizeof(backing)]) continue;  /* buffer edge */
            hal_memcpy_toio_aligned(dest, src, (size_t)s);
            CHECK(memcmp(dest, src, (size_t)s) == 0);
        }
    }

    /* Second, larger sweep: > 64 bytes, so the bulk tail path is hit */
    {
        uint8_t backing2[1100];
        uint8_t src2[1004];
        uint32_t i;
        for (i = 0; i < sizeof(src2); i++)
            src2[i] = (uint8_t)(i * 11u);
        for (oi = 0; oi < sizeof(offsets) / sizeof(offsets[0]); oi++) {
            int off = offsets[oi];
            for (si = 0; si < 4; si++) {
                int s = 1 + si * 250;     /* 1, 251, 501, 751 */
                memset(backing2, 0, sizeof(backing2));
                uint8_t* dest = &backing2[off];
                if (dest + s > &backing2[sizeof(backing2)]) continue;
                hal_memcpy_toio_aligned(dest, src2, (size_t)s);
                CHECK(memcmp(dest, src2, (size_t)s) == 0);
            }
        }
    }

    return 0;
}

int main(void) {
    test_mmio_map();
    test_mmio_accessors();
    test_barriers_and_timers();
    test_memcpy_toio();
    test_memcpy_toio_aligned();

    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures;
}
