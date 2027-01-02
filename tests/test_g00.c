#include <visuald/reallive.h>
#include <string.h>
#include <stdlib.h>
#include "test.h"

/* A filled allocation exposes skipped pixels without depending on malloc. */
static void *filled_alloc(void *user, size_t n) {
    void *p = malloc(n);
    if (p) {
        memset(p, 0xa5, n);
        ++*(size_t *)user;
    }
    return p;
}
static void *filled_realloc(void *user, void *p, size_t n) {
    if (!p) return filled_alloc(user, n);
    return realloc(p, n);
}
static void filled_free(void *user, void *p) {
    if (p) {
        --*(size_t *)user;
        free(p);
    }
}
static int dense_case(void) {
    uint8_t rgb[] = {0, 2, 0, 1, 0, 15, 0, 0, 0, 6, 0, 0, 0, 3, 1, 2, 3, 8, 7, 6};
    uint8_t indexed[] = {1, 2, 0, 1, 0, 17, 0, 0, 0, 8, 0, 0, 0, 255, 1, 0, 4, 3, 2, 1, 0, 0};
    const uint8_t a[] = {3, 2, 1, 255, 6, 7, 8, 255}, b[] = {2, 3, 4, 1, 2, 3, 4, 1};
    size_t live = 0;
    rl_alloc_t alloc = {filled_alloc, filled_realloc, filled_free, &live};
    rl_image_t im = {0};
    rl_slice_t s = {rgb, sizeof rgb};
    CHECK(rl_g00_decode(s, NULL, &alloc, &im) == RL_OK);
    CHECK(im.rgba_size == sizeof a && !memcmp(im.rgba, a, sizeof a));
    rl_image_free(&im);
    s.data = indexed;
    s.size = sizeof indexed;
    CHECK(rl_g00_decode(s, NULL, &alloc, &im) == RL_OK);
    CHECK(im.rgba_size == sizeof b && !memcmp(im.rgba, b, sizeof b));
    rl_image_free(&im);
    indexed[sizeof indexed - 1] = 1; /* Bad palette index after one written pixel. */
    CHECK(rl_g00_decode(s, NULL, &alloc, &im) == RL_ERR_BAD_FORMAT);
    CHECK(!live && !im.rgba && !im.regions && !im.rgba_size && !im.width);
    return 0;
}
static int sample(uint8_t *p, size_t len, uint8_t alpha) {
    rl_image_t im = {0};
    rl_slice_t s = {p, len};
    for (size_t i = 0; i < len; ++i) {
        s.size = i;
        CHECK(rl_g00_decode(s, NULL, NULL, &im) != RL_OK);
    }
    s.size = len;
    CHECK(rl_g00_decode(s, NULL, NULL, &im) == RL_OK);
    CHECK(im.rgba_size == 4 && im.rgba[0] == 3 && im.rgba[1] == 2 && im.rgba[2] == 1 &&
          im.rgba[3] == alpha);
    if (*p == 2) CHECK(im.region_count == 1 && im.regions[0].origin_x == -1);
    rl_image_free(&im);
    rl_image_free(&im);
    rl_limits_t l = rl_default_limits();
    l.max_alloc_bytes = 1;
    CHECK(rl_g00_decode(s, &l, NULL, &im) == RL_ERR_OVERFLOW);
    if (*p == 0) {
        /* Both header sizes describe three scratch bytes and four RGBA bytes. */
        l.max_alloc_bytes = 6;
        CHECK(rl_g00_decode(s, &l, NULL, &im) == RL_ERR_OVERFLOW && !im.rgba);
        for (size_t budget = 7; budget <= 8; ++budget) {
            l.max_alloc_bytes = budget;
            CHECK(rl_g00_decode(s, &l, NULL, &im) == RL_OK);
            CHECK(im.rgba_size == 4 && im.rgba[0] == 3 && im.rgba[3] == 255);
            rl_image_free(&im);
        }
    }
    return 0;
}
static int duplicate_case(void) {
    /* Two 1x1 regions, one 212-byte block. The second row refers back to it. */
    uint8_t file[326] = {2, 2, 0, 1, 0, 2};
    uint8_t body[232] = {2, 0, 0, 0, 20, 0, 0, 0, 212, 0, 0, 0, 20, 0, 0, 0, 44, 255, 255, 255};
    file[25] = file[49] = 3;
    file[57] = 13;
    file[58] = 1;
    file[61] = 232;
    body[20] = 1;
    body[22] = 1;
    body[142] = 1;
    body[144] = 1;
    body[228] = 9;
    body[229] = 10;
    body[230] = 11;
    body[231] = 12;
    for (size_t i = 0; i < 29; ++i) {
        file[65 + 9 * i] = 255;
        memcpy(file + 66 + 9 * i, body + 8 * i, 8);
    }
    rl_slice_t s = {file, sizeof file};
    rl_image_t im = {0};
    const uint8_t expected[] = {11, 10, 9, 12, 11, 10, 9, 12};
    CHECK(rl_g00_decode(s, NULL, NULL, &im) == RL_OK);
    CHECK(im.region_count == 2 && im.rgba_size == 8 && im.regions[1].pixel_offset == 4);
    CHECK(im.regions[1].origin_x == 3 && !memcmp(im.rgba, expected, 8));
    rl_image_free(&im);
    file[49] = 4;
    CHECK(rl_g00_decode(s, NULL, NULL, &im) == RL_ERR_UNSUPPORTED);
    file[49] = 3;
    file[33] = file[41] = 1;
    CHECK(rl_g00_decode(s, NULL, NULL, &im) == RL_ERR_UNSUPPORTED);
    file[33] = file[41] = 0;
    file[84] = 45;
    CHECK(rl_g00_decode(s, NULL, NULL, &im) == RL_ERR_BAD_FORMAT);
    file[84] = 44;
    file[79] = 21;
    CHECK(rl_g00_decode(s, NULL, NULL, &im) == RL_ERR_BAD_FORMAT);
    return 0;
}

static void store_u32_le(uint8_t *p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (i * 8));
}
static void store_region(uint8_t *p, uint32_t x, uint32_t y, uint32_t right, uint32_t bottom,
                         int32_t ox, int32_t oy) {
    store_u32_le(p, x);
    store_u32_le(p + 4, y);
    store_u32_le(p + 8, right);
    store_u32_le(p + 12, bottom);
    store_u32_le(p + 16, (uint32_t)ox);
    store_u32_le(p + 20, (uint32_t)oy);
}
static int multi_region_case(void) {
    /* Two different regions and an exact repeat of the first; B has a sparse tile. */
    uint8_t file[602] = {2, 6, 0, 4, 0};
    uint8_t body[456] = {0};
    const uint8_t a[] = {10, 20, 30, 40, 50, 60, 70, 80};
    const uint8_t b[] = {11, 22, 33, 255};
    const uint8_t expected[] = {30, 20, 10, 40, 70, 60, 50, 80,  0,  0,  0,  0,  0,  0,  0,  0,
                                0,  0,  0,  0,  33, 22, 11, 255, 30, 20, 10, 40, 70, 60, 50, 80};
    store_u32_le(file + 5, 3);
    store_region(file + 9, 0, 0, 1, 0, 1, -2);
    store_region(file + 33, 3, 1, 4, 2, -3, 5);
    memcpy(file + 57, file + 9, 24);
    store_u32_le(file + 81, 521);
    store_u32_le(file + 85, 456);
    store_u32_le(body, 3);
    store_u32_le(body + 4, 28);
    store_u32_le(body + 8, 216);
    store_u32_le(body + 12, 244);
    store_u32_le(body + 16, 212);
    store_u32_le(body + 20, 28);
    store_u32_le(body + 24, 0u - 216u);
    uint8_t *block_a = body + 28, *block_b = body + 244;
    block_a[0] = 1;
    block_a[2] = 1;
    block_a[122] = 2;
    block_a[124] = 1;
    memcpy(block_a + 208, a, sizeof a);
    block_b[0] = 1;
    block_b[2] = 1;
    block_b[116] = 1;
    block_b[118] = 1;
    block_b[122] = 1;
    block_b[124] = 1;
    memcpy(block_b + 208, b, sizeof b);
    for (size_t i = 0; i < 57; ++i) {
        file[89 + 9 * i] = 255;
        memcpy(file + 90 + 9 * i, body + 8 * i, 8);
    }
    rl_image_t im = {0};
    rl_slice_t s = {file, sizeof file};
    size_t live = 0;
    rl_alloc_t alloc = {filled_alloc, filled_realloc, filled_free, &live};
    CHECK(rl_g00_decode(s, NULL, &alloc, &im) == RL_OK);
    CHECK(im.type == 2 && im.width == 6 && im.height == 4 && im.region_count == 3 &&
          im.rgba_size == sizeof expected);
    const rl_g00_region_t *r = im.regions;
    CHECK(r[0].x == 0 && r[0].y == 0 && r[0].width == 2 && r[0].height == 1 && r[0].origin_x == 1 &&
          r[0].origin_y == -2 && r[0].pixel_offset == 0);
    CHECK(r[1].x == 3 && r[1].y == 1 && r[1].width == 2 && r[1].height == 2 &&
          r[1].origin_x == -3 && r[1].origin_y == 5 && r[1].pixel_offset == 8);
    CHECK(r[2].x == 0 && r[2].y == 0 && r[2].width == 2 && r[2].height == 1 && r[2].origin_x == 1 &&
          r[2].origin_y == -2 && r[2].pixel_offset == 24);
    CHECK(!memcmp(im.rgba, expected, sizeof expected));
    rl_image_free(&im);
    CHECK(!live);
    return 0;
}

int main(void) {
    CHECK(dense_case() == 0);
    CHECK(multi_region_case() == 0);
    CHECK(duplicate_case() == 0);
    uint8_t a[] = {0, 1, 0, 1, 0, 12, 0, 0, 0, 3, 0, 0, 0, 1, 1, 2, 3};
    uint8_t b[] = {1, 1, 0, 1, 0, 16, 0, 0, 0, 7, 0, 0, 0, 127, 1, 0, 1, 2, 3, 4, 0};
    uint8_t c[293] = {2, 1, 0, 1, 0, 1};
    memset(c + 25, 255, 4);
    c[33] = 4;
    c[34] = 1;
    c[37] = 224;
    uint8_t body[224] = {1, 0, 0, 0, 12, 0, 0, 0, 212};
    body[12] = 1;
    body[14] = 1;
    body[134] = 1;
    body[136] = 1;
    memcpy(body + 220, b + 16, 4);
    for (size_t i = 0; i < 28; ++i) {
        c[41 + i * 9] = 255;
        memcpy(c + 42 + i * 9, body + 8 * i, 8);
    }
    CHECK(sample(a, sizeof a, 255) == 0);
    a[9] = 4;
    CHECK(sample(a, sizeof a, 255) == 0);
    a[9] = 3;
    CHECK(sample(b, sizeof b, 4) == 0);
    CHECK(sample(c, sizeof c, 4) == 0);
    rl_image_t im = {0};
    rl_slice_t s = {a, sizeof a};
    a[9] = 5;
    CHECK(rl_g00_decode(s, NULL, NULL, &im) == RL_ERR_BAD_FORMAT);
    a[9] = 3;
    a[13] = 0;
    CHECK(rl_g00_decode(s, NULL, NULL, &im) == RL_ERR_BAD_FORMAT);
    memset(a + 1, 255, 4);
    CHECK(rl_g00_decode(s, NULL, NULL, &im) == RL_ERR_OVERFLOW);
    return 0;
}
