#include "rl_internal.h"
#include "test.h"
int main(void) {
    const uint8_t bytes[] = {1,2,0,128};
    rl_reader_t r = {bytes,4,0};
    uint32_t v = 0;
    uint16_t w;
    uint8_t b;
    int32_t i;
    size_t n = 3;
    CHECK(rl_read_u8(&r,&b) && b == 1);
    CHECK(!rl_read_u32_le(&r,&v) && r.pos == 1 && v == 0);
    CHECK(rl_read_u16_le(&r,&w) && w == 2);
    CHECK(!rl_read_u16_le(&r,&w) && r.pos == 3);
    r.pos = 0;
    CHECK(rl_read_i32_le(&r,&i) && i == INT32_MIN + 513);
    CHECK(!rl_read_u8(&r,&b));
    r.pos = SIZE_MAX;
    CHECK(!rl_read_u8(&r,&b));
    CHECK(!rl_mul(SIZE_MAX,2,&n) && !rl_add(SIZE_MAX,1,&n) && n == 3);
    CHECK(rl_mul(0,SIZE_MAX,&n) && n == 0);
    CHECK(rl_abi_version() == 1);
    rl_buffer_free(NULL);
    return 0;
}
