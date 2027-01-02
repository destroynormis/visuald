#include <visuald/reallive.h>
#include <string.h>
#include "test.h"
#include "visuald_stdio.h"

typedef struct {
    rl_slice_t bytes;
    rl_result_t result;
    unsigned calls;
} source_t;

static rl_result_t provide(void *user, uint8_t *dst, size_t capacity, size_t *count) {
    source_t *src = user;
    ++src->calls;
    if (capacity != RL_SEEN_MASK_SIZE + 1u) return RL_ERR_INVALID_ARG;
    *count = src->bytes.size;
    if (*count <= capacity) memcpy(dst, src->bytes.data, *count);
    return src->result;
}

static int provider_cases(rl_slice_t raw, rl_slice_t mask) {
    source_t src = {mask, RL_OK, 0};
    rl_buffer_t out = {0};
    rl_limits_t limits = rl_default_limits();
    rl_alloc_t invalid = {0};
    rl_slice_t bad_input = {NULL, 1};
    out.size = 7;
    CHECK(rl_seen_extract_with_provider(raw, NULL, NULL, NULL, NULL, &out) ==
          RL_ERR_SOURCE_MISSING);
    CHECK(rl_seen_extract_with_file(raw, NULL, NULL, NULL, &out) == RL_ERR_SOURCE_MISSING);
    CHECK(rl_seen_extract_with_file(raw, "", NULL, NULL, &out) == RL_ERR_SOURCE_MISSING);
    CHECK(rl_seen_extract_with_provider(raw, provide, &src, NULL, NULL, NULL) ==
          RL_ERR_INVALID_ARG);
    CHECK(rl_seen_extract_with_provider(bad_input, provide, &src, NULL, NULL, &out) ==
          RL_ERR_INVALID_ARG);
    CHECK(rl_seen_extract_with_provider(raw, provide, &src, NULL, &invalid, &out) ==
          RL_ERR_INVALID_ARG);
    limits.struct_size = 0;
    CHECK(rl_seen_extract_with_provider(raw, provide, &src, &limits, NULL, &out) ==
          RL_ERR_INVALID_ARG);
    CHECK(!src.calls && !out.data && out.size == 7);
    /* A provider error takes precedence even if it filled the buffer. */
    const rl_result_t failures[] = {RL_ERR_SOURCE_MISSING, RL_ERR_SOURCE_DENIED, RL_ERR_SOURCE_IO};
    for (size_t i = 0; i < sizeof failures / sizeof failures[0]; ++i) {
        src.result = failures[i];
        CHECK(rl_seen_extract_with_provider(raw, provide, &src, NULL, NULL, &out) == failures[i]);
        CHECK(src.calls == i + 1 && !out.data && out.size == 7);
        CHECK(strstr(rl_result_str(failures[i]), "SEEN source") != NULL);
    }
    src.result = RL_OK;
    CHECK(strstr(rl_result_str(RL_ERR_SOURCE_SIZE), "256") != NULL);
    const size_t sizes[] = {0, 255, 257, SIZE_MAX};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        src.bytes.size = sizes[i];
        CHECK(rl_seen_extract_with_provider(raw, provide, &src, NULL, NULL, &out) ==
              RL_ERR_SOURCE_SIZE);
        CHECK(!out.data && out.size == 7);
    }
    src.bytes = mask;
    limits = rl_default_limits();
    limits.max_alloc_bytes = 2;
    CHECK(rl_seen_extract_with_provider(raw, provide, &src, &limits, NULL, &out) ==
          RL_ERR_OVERFLOW);
    CHECK(!out.data && out.size == 7);
    limits.max_alloc_bytes = 3;
    out.size = 0;
    src.calls = 0;
    CHECK(rl_seen_extract_with_provider(raw, provide, &src, &limits, NULL, &out) == RL_OK);
    CHECK(src.calls == 1 && out.size == 1 && out.data[0] == 42);
    rl_buffer_free(&out);
    CHECK(!out.data && !out.size);
    return 0;
}

int main(void) {
    uint8_t p[80474] = {128, 56, 1, 0, 218, 1};
    uint8_t *q = p + 80000;
    q[0] = 208;
    q[1] = 1;
    q[4] = 18;
    q[5] = 39;
    q[32] = 208;
    q[33] = 1;
    q[36] = 1;
    q[40] = 10;
    uint8_t bytes[RL_SEEN_MASK_SIZE + 1u];
    for (size_t i = 0; i < sizeof bytes; ++i) bytes[i] = (uint8_t)(i * 17u + 3u);
    rl_slice_t mask = {bytes, RL_SEEN_MASK_SIZE};
    q[464] = 10;
    q[468] = 1;
    q[472] = bytes[8] ^ 1;
    q[473] = bytes[9] ^ 42;
    rl_slice_t s = {p, sizeof p}, entry;
    rl_seen_t a = {0};
    rl_buffer_t b = {0};
    CHECK(rl_seen_open(s, &a) == RL_OK);
    CHECK(rl_seen_get_raw(&a, 9999, &entry) == RL_ERR_NOT_FOUND);
    CHECK(rl_seen_get_raw(&a, 0, &entry) == RL_OK);
    CHECK(provider_cases(entry, mask) == 0);
    b.size = 7;
    CHECK(rl_seen_extract(entry, NULL, NULL, &b) == RL_ERR_UNSUPPORTED && b.size == 7);
    rl_slice_t invalid[] = {{NULL, 0}, {NULL, 256}, {bytes, 0}, {bytes, 255}, {bytes, 257}};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        CHECK(rl_seen_extract_with_mask(entry, invalid[i], NULL, NULL, &b) == RL_ERR_INVALID_ARG);
        CHECK(b.size == 7 && !b.data);
    }
    rl_limits_t limits = rl_default_limits();
    limits.max_alloc_bytes = 2;
    CHECK(rl_seen_extract_with_mask(entry, mask, &limits, NULL, &b) == RL_ERR_OVERFLOW &&
          b.size == 7);
    limits.max_alloc_bytes = 3;
    rl_slice_t short_entry = {entry.data, entry.size - 1};
    CHECK(rl_seen_extract_with_mask(short_entry, mask, NULL, NULL, &b) == RL_ERR_TRUNCATED &&
          b.size == 7);
    CHECK(rl_seen_extract_with_mask(entry, mask, &limits, NULL, &b) == RL_OK && b.size == 1 &&
          *b.data == 42);
    rl_buffer_free(&b);
    /* 232 literal bytes span 261 packed bytes and cross the mask boundary. */
    uint8_t large[472 + 261] = {0};
    memcpy(large, q, 472);
    large[36] = 232;
    large[40] = 13;
    large[41] = 1;
    large[464] = 13;
    large[465] = 1;
    large[468] = 232;
    for (size_t i = 0; i < 261; ++i) {
        uint8_t value = (uint8_t)(i % 9u ? i - i / 9u - 1u : 255u);
        large[472 + i] = value ^ bytes[(8u + i) % 256u];
    }
    rl_slice_t full = {large, sizeof large};
    CHECK(rl_seen_extract_with_mask(full, mask, NULL, NULL, &b) == RL_OK && b.size == 232);
    for (size_t i = 0; i < b.size; ++i) CHECK(b.data[i] == i);
    rl_buffer_free(&b);
    q[4] = 0;
    CHECK(rl_seen_extract_with_mask(entry, mask, NULL, NULL, &b) == RL_ERR_UNSUPPORTED);
    --s.size;
    CHECK(rl_seen_open(s, &a) == RL_ERR_BAD_FORMAT);
    s.size = 40000;
    CHECK(rl_seen_open(s, &a) == RL_ERR_TRUNCATED);
    memcpy(p, "PACL", 4);
    CHECK(rl_seen_open(s, &a) == RL_ERR_BAD_FORMAT);
    for (s.size = 0; s.size < 2; ++s.size) CHECK(rl_seen_open(s, &a) == RL_ERR_TRUNCATED);
    return 0;
}
