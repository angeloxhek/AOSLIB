/* Tests for the aos utility helpers (src/aos_utils.c): kstrtoull,
 * kstrtoll, kstrtoint, kstrtobool, strnchr, to_upper, is_digit, and
 * the hardened BMP loader — including corrupt/truncated headers
 * that must be rejected without OOB reads. */
#include "test_framework.h"
#include "mock_aos.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <aos/utils.h>

static int failures = 0;

/* ------------------------------------------------------------------ */
/* helpers for loading test BMPs through the in-memory vfs registry      */
/* ------------------------------------------------------------------ */

static void write_le16_at(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}
static void write_le32_at(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

typedef struct {
    uint8_t data[64 * 1024];
    size_t size;
} bmp_builder_t;

/* Build a minimal BMP in memory. The data block is written at offset
 * 54; pixels are written exactly like the standard: top-down for
 * height < 0, bottom-up otherwise. */
static void build_bmp_header(bmp_builder_t* b, int width, int height, uint16_t bpp, const uint8_t* pixels, uint64_t pixels_size) {
    uint8_t* p = b->data;
    memset(b->data, 0, sizeof(b->data));
    /* file header (14 bytes) */
    p[0] = 'B'; p[1] = 'M';
    write_le32_at(p + 2, (uint32_t)(pixels_size + 54));
    write_le32_at(p + 10, 54u);
    /* info header (40 bytes at offset 14) */
    write_le32_at(p + 14, 40u);
    write_le32_at(p + 18, (uint32_t)(uint32_t)width);
    write_le32_at(p + 22, (uint32_t)(int32_t)height);
    write_le16_at(p + 26, 1u);
    write_le16_at(p + 28, (uint16_t)bpp);
    write_le32_at(p + 34, (uint32_t)pixels_size);
    /* pixel block at offset 54 */
    memcpy(p + 54, pixels, pixels_size);
    b->size = 54 + pixels_size;
}

static image_t* load_bmp_with(bmp_builder_t* b) {
    /* point the vfs mock at the generated file */
    vfs_test_clear();
    if (vfs_test_register_file("test.bmp", b->data, b->size) < 0) return NULL;
    return load_bmp("test.bmp");
}

/* ------------------------------------------------------------------ */
/* number/string helpers                                                */
/* ------------------------------------------------------------------ */

static void test_to_upper_strnchr_is_digit(void) {
    char buf[] = "abc DeF 123";
    CHECK(to_upper(buf) == buf);
    CHECK_STR(buf, "ABC DEF 123");
    CHECK(to_upper(NULL) == NULL);

    CHECK(is_digit("123") == 1);
    CHECK(is_digit("-123") == 1);
    CHECK(is_digit("12-34") == 0);
    CHECK(is_digit("") == 0);
    CHECK(is_digit("-") == 0);
    CHECK(is_digit(NULL) == 0);

    CHECK(is_digit("42") == 1);

    CHECK(strnchr("hello world", 11, 'w') != NULL);
    CHECK(strnchr("hello world", 5, 'w') == NULL);
    CHECK(strnchr("hello", 5, 'o') != NULL);
    CHECK(strnchr(NULL, 3, 'x') == NULL);
}

static void test_kstrtoull(void) {
    unsigned long long v = 0;
    CHECK_EQ(kstrtoull("123", 10, &v), 0);
    CHECK_EQ(v, 123);
    CHECK_EQ(kstrtoull("0x1F", 16, &v), 0);
    CHECK_EQ(v, 31);
    CHECK_EQ(kstrtoull("-1", 10, &v), -1);        /* negative rejected */
    CHECK_EQ(kstrtoull("abc", 10, &v), -1);
    CHECK_EQ(kstrtoull("12x", 10, &v), -1);       /* trailing garbage rejected */
    CHECK_EQ(kstrtoull("123\n", 10, &v), 0);      /* trailing newline ok */
    CHECK_EQ(kstrtoull(NULL, 10, &v), -1);
    CHECK_EQ(kstrtoull("42", 10, NULL), -1);
    /* ULLONG_MAX is reported as range error */
    CHECK_EQ(kstrtoull("18446744073709551615", 10, &v), -7);
}

static void test_kstrtoll(void) {
    long long v = 0;
    CHECK_EQ(kstrtoll("-123", 10, &v), 0);
    CHECK_EQ(v, -123);
    CHECK_EQ(kstrtoll("+99", 10, &v), 0);
    CHECK_EQ(v, 99);
    CHECK_EQ(kstrtoll("abc", 10, &v), -1);
    CHECK_EQ(kstrtoll("12x", 10, &v), -1);
    CHECK_EQ(kstrtoll("123\n", 10, &v), 0);
    CHECK_EQ(kstrtoll("9223372036854775807", 10, &v), -7);   /* LLONG_MAX → range */
    CHECK_EQ(kstrtoll("-9223372036854775808", 10, &v), -7); /* LLONG_MIN → range */
}

static void test_kstrtoint_kstrtobool(void) {
    int i = 0;
    CHECK_EQ(kstrtoint("42", 10, &i), 0);
    CHECK_EQ(i, 42);
    CHECK_EQ(kstrtoint("99999999999", 10, &i), -7);  /* out of int range */
    CHECK_EQ(kstrtoint("99999999999", 10, NULL), -1);

    bool b = false;
    CHECK_EQ(kstrtobool("true", &b), 0);
    CHECK(b == true);
    CHECK_EQ(kstrtobool("1", &b), 0);
    CHECK(b == true);
    CHECK_EQ(kstrtobool("false", &b), 0);
    CHECK(b == false);
    CHECK_EQ(kstrtobool("0", &b), 0);
    CHECK(b == false);
    CHECK_EQ(kstrtobool("yes", &b), 0);
    CHECK(b == true);
    CHECK_EQ(kstrtobool("no", &b), 0);
    CHECK(b == false);
    CHECK_EQ(kstrtobool("junk", &b), -1);
    CHECK_EQ(kstrtobool("TRUE", &b), 0);
    CHECK(b == true);
    CHECK_EQ(kstrtobool("FALSE", &b), 0);
    CHECK(b == false);
    CHECK_EQ(kstrtobool(NULL, &b), -1);
    CHECK_EQ(kstrtobool("true", NULL), -1);
}

/* ------------------------------------------------------------------ */
/* BMP loader                                                            */
/* ------------------------------------------------------------------ */

/* Build a minimal BMP in memory. data_offset defaults to 54.
 * Pixel rows are written exactly like the standard: top-down for
 * height < 0, bottom-up otherwise. */

static void test_bmp_bottom_up_24bpp(void) {
    /* 2x2 24bpp bottom-up: file row 0 = bottom row, row 1 = top row,
     * each row holds 2 pixels x 3 bytes = 6 bytes, padded to 8. */
    uint8_t pixels[16] = {
        /* file row 0 (bottom): */
        0x22, 0x33, 0x11,             /* pixel 0: B=0x22, G=0x33, R=0x11 */
        0x44, 0x55, 0x66,             /* pixel 1: B=0x44, G=0x55, R=0x66 */
        0x00, 0x00,                   /* padding */
        /* file row 1 (top): */
        0x11, 0x22, 0x33,             /* pixel 2: B=0x11, G=0x22, R=0x33 */
        0x44, 0x55, 0x66,             /* pixel 3: B=0x44, G=0x55, R=0x66 */
        0x00, 0x00,                   /* padding */
    };
    /* easier to write pixels byte-wise into the header directly */
    bmp_builder_t b;
    build_bmp_header(&b, 2, 2, 24, pixels, sizeof(pixels));
    image_t* img = load_bmp_with(&b);
    CHECK(img != NULL);
    if (img) {
        CHECK_EQ(img->width, 2);
        CHECK_EQ(img->height, 2);
        /* top-left pixel = file row 1 (top), first pixel = (B=0x11,G=0x22,R=0x33) */
        CHECK_EQ(img->pixels[0], ((uint32_t)0xFF << 24) | (0x33 << 16) | (0x22 << 8) | 0x11);
        /* top-right pixel = file row 1, second pixel = (B=0x44,G=0x55,R=0x66) */
        CHECK_EQ(img->pixels[1], ((uint32_t)0xFF << 24) | (0x66 << 16) | (0x55 << 8) | 0x44);
        /* bottom-left pixel = file row 0, first pixel (B=0x22,G=0x33,R=0x11) */
        CHECK_EQ(img->pixels[2], ((uint32_t)0xFF << 24) | (0x11 << 16) | (0x33 << 8) | 0x22);
        /* bottom-right = file row 0, second pixel (B=0x44,G=0x55,R=0x66) */
        CHECK_EQ(img->pixels[3], ((uint32_t)0xFF << 24) | (0x66 << 16) | (0x55 << 8) | 0x44);
        free_image(img);
    }
}

static void test_bmp_top_down_32bpp(void) {
    /* 2x2 top-down (height = -2) 32bpp: file row 0 = top row */
    uint8_t pixels[32] = {
        /* top row: pixel 0 (A=0xAA,B=0x11,G=0x22,R=0x33), pixel 1 (A=0xBB,B=0x44,G=0x55,R=0x66) */
        0x11, 0x22, 0x33, 0xAA,   0x44, 0x55, 0x66, 0xBB,
        /* bottom row: pixel 2 (A=0xCC,B=0x77,G=0x88,R=0x99), pixel 3 (A=0xDD,B=0x11,G=0x22,R=0x33) */
        0x77, 0x88, 0x99, 0xCC,   0x11, 0x22, 0x33, 0xDD,
    };
    bmp_builder_t b;
    build_bmp_header(&b, 2, -2, 32, pixels, sizeof(pixels));
    image_t* img = load_bmp_with(&b);
    CHECK(img != NULL);
    if (img) {
        CHECK_EQ(img->width, 2);
        CHECK_EQ(img->height, 2);
        CHECK_EQ(img->pixels[0], 0xAA000000u | (0x33 << 16) | (0x22 << 8) | 0x11);
        CHECK_EQ(img->pixels[1], 0xBB000000u | (0x66 << 16) | (0x55 << 8) | 0x44);
        CHECK_EQ(img->pixels[2], 0xCC000000u | (0x99 << 16) | (0x88 << 8) | 0x77);
        free_image(img);
    }
}

static void test_bmp_rejects_corrupt(void) {
    uint8_t tiny[20] = { 'B','M' };
    /* bad magic */
    vfs_test_clear();
    CHECK(vfs_test_register_file("bad.bmp", tiny, sizeof(tiny)) >= 0);
    CHECK(load_bmp("bad.bmp") == NULL);

    /* magic present but file truncated (< 54 bytes) */
    uint8_t short_data[40];
    memset(short_data, 0, sizeof(short_data));
    short_data[0] = 'B'; short_data[1] = 'M';
    vfs_test_clear();
    CHECK(vfs_test_register_file("short.bmp", short_data, sizeof(short_data)) >= 0);
    CHECK(load_bmp("short.bmp") == NULL);

    /* unsupported bpp (16) */
    uint8_t bpp16[54 + 8];
    memset(bpp16, 0, sizeof(bpp16));
    bpp16[0] = 'B'; bpp16[1] = 'M';
    bpp16[10] = 54;  /* data offset */
    bpp16[18] = 1; bpp16[19] = 0; bpp16[20] = 0; bpp16[21] = 0;      /* width = 1 */
    bpp16[22] = 1; bpp16[23] = 0; bpp16[24] = 0; bpp16[25] = 0;      /* height = 1 */
    bpp16[28] = 16; bpp16[29] = 0;                                  /* bpp = 16 */
    vfs_test_clear();
    CHECK(vfs_test_register_file("bpp16.bmp", bpp16, sizeof(bpp16)) >= 0);
    CHECK(load_bmp("bpp16.bmp") == NULL);

    /* data_offset beyond EOF must be rejected, not read */
    uint8_t oob[54];
    memset(oob, 0, sizeof(oob));
    oob[0] = 'B'; oob[1] = 'M';
    oob[10] = 0xFF; oob[11] = 0xFF; oob[12] = 0xFF; oob[13] = 0x7F;  /* huge offset */
    oob[18] = 4; oob[19] = 0; oob[20] = 0; oob[21] = 0;             /* width = 4 */
    oob[22] = 4; oob[23] = 0; oob[24] = 0; oob[25] = 0;             /* height = 4 */
    oob[28] = 24; oob[29] = 0;                                      /* bpp = 24 */
    vfs_test_clear();
    CHECK(vfs_test_register_file("oob.bmp", oob, sizeof(oob)) >= 0);
    CHECK(load_bmp("oob.bmp") == NULL);
}

int main(void) {
    test_to_upper_strnchr_is_digit();
    test_kstrtoull();
    test_kstrtoll();
    test_kstrtoint_kstrtobool();
    test_bmp_bottom_up_24bpp();
    test_bmp_top_down_32bpp();
    test_bmp_rejects_corrupt();

    if (failures) {
        fprintf(stderr, "FAILED: %d check(s)\n", failures);
        return 1;
    }
    printf("test_aos_utils: PASS\n");
    return 0;
}
