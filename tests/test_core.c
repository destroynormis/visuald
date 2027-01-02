#include <visuald/core.h>
#include "test.h"

#if defined(VISUALD_SHARED) || defined(VISUALD_BUILDING) || defined(RL_ABI_VERSION)
#  error "Core must not depend on RealLive"
#endif

int main(void) {
    const uint8_t bytes[] = {1, 2, 0, 128};
    visuald_reader r = {bytes, 4, 0};
    uint32_t v = 0;
    uint16_t w;
    uint8_t b;
    int32_t i;
    size_t n = 3;
    CHECK(!visuald_has(NULL, 0) && visuald_has(&r, 4) && !visuald_has(&r, 5));
    CHECK(!visuald_read_u8(&r, NULL) && !visuald_read_u16_le(&r, NULL));
    CHECK(!visuald_read_u32_le(&r, NULL) && !visuald_read_i32_le(&r, NULL) && r.pos == 0);
    CHECK(visuald_read_u8(&r, &b) && b == 1);
    CHECK(!visuald_read_u32_le(&r, &v) && r.pos == 1 && v == 0);
    CHECK(visuald_read_u16_le(&r, &w) && w == 2);
    CHECK(!visuald_read_u16_le(&r, &w) && r.pos == 3 && w == 2);
    r.pos = 0;
    CHECK(visuald_read_i32_le(&r, &i) && i == INT32_MIN + 513);
    CHECK(visuald_has(&r, 0) && !visuald_read_u8(&r, &b) && b == 1 && r.pos == 4);
    CHECK(!visuald_read_i32_le(&r, &i) && i == INT32_MIN + 513 && r.pos == 4);
    r.pos = SIZE_MAX;
    CHECK(!visuald_read_u8(&r, &b) && !visuald_has(&r, 0));
    visuald_reader empty = {NULL, 0, 0};
    CHECK(!visuald_has(&empty, 0) && !visuald_read_u8(&empty, &b));
    CHECK(!visuald_read_u32_le(NULL, &v) && v == 0);
    const uint8_t limits[] = {0, 0, 0, 128, 255, 255, 255, 127, 255, 255, 255, 255};
    visuald_reader edge = {limits, sizeof limits, 0};
    CHECK(visuald_read_i32_le(&edge, &i) && i == INT32_MIN);
    CHECK(visuald_read_i32_le(&edge, &i) && i == INT32_MAX);
    CHECK(visuald_read_u32_le(&edge, &v) && v == UINT32_MAX);
    CHECK(visuald_range_fits(0, 0, 0) && visuald_range_fits(SIZE_MAX, SIZE_MAX, 0));
    CHECK(!visuald_range_fits(SIZE_MAX, SIZE_MAX, 1) && !visuald_range_fits(0, 1, 0));
    CHECK(!visuald_size_add(0, 0, NULL) && !visuald_size_mul(0, 0, NULL));
    CHECK(!visuald_size_mul(SIZE_MAX, 2, &n) && !visuald_size_add(SIZE_MAX, 1, &n) && n == 3);
    CHECK(visuald_size_mul(0, SIZE_MAX, &n) && n == 0);
    CHECK(visuald_size_add(SIZE_MAX - 1, 1, &n) && n == SIZE_MAX);
    CHECK(visuald_size_mul(n, 1, &n) && n == SIZE_MAX);
    return 0;
}
