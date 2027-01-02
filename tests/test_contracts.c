#include <visuald/reallive.h>
#include <string.h>
#include "test.h"
#include <stdlib.h>

typedef struct {
    size_t allowed, live;
} stats;
static void *allocate(void *ctx, size_t bytes) {
    stats *s = ctx;
    if (!s->allowed) return NULL;
    --s->allowed;
    void *p = malloc(bytes);
    if (p) ++s->live;
    return p;
}
static void *resize(void *ctx, void *ptr, size_t bytes) {
    (void)ctx;
    return realloc(ptr, bytes);
}
static void release(void *ctx, void *ptr) {
    stats *s = ctx;
    --s->live;
    free(ptr);
}
static rl_result_t supply(void *ctx, uint8_t *dst, size_t capacity, size_t *count) {
    const rl_slice_t *src = ctx;
    if (capacity < src->size) return RL_ERR_OVERFLOW;
    memcpy(dst, src->data, src->size);
    *count = src->size;
    return RL_OK;
}
int main(void) {
    CHECK(rl_abi_version() == 1);
    rl_gameexe_t cfg = {0};
    rl_image_t image = {0};
    rl_audio_t audio = {0};
    rl_buffer_t code = {0};
    const uint8_t synthetic[RL_SEEN_MASK_SIZE] = {7, 11};
    rl_slice_t mask = {synthetic, sizeof synthetic};
    rl_seen_t seen = {0};
    rl_ovk_t voice = {0};
    cfg.count = 7;
    image.width = 7;
    audio.sample_count = 7;
    code.size = 7;
    seen.src.size = 7;
    voice.count = 7;
    for (size_t i = 0; i < 2; ++i) {
        rl_slice_t s = {NULL, i};
        rl_result_t e = i ? RL_ERR_INVALID_ARG : RL_ERR_TRUNCATED;
        CHECK(rl_gameexe_parse(s, NULL, &cfg) == e && cfg.count == 7);
        CHECK(rl_g00_decode(s, NULL, NULL, &image) == e && image.width == 7);
        CHECK(rl_nwa_decode(s, NULL, NULL, &audio) == e && audio.sample_count == 7);
        CHECK(rl_seen_extract_with_mask(s, mask, NULL, NULL, &code) == e && code.size == 7);
        CHECK(rl_seen_open(s, &seen) == e && seen.src.size == 7);
        CHECK(rl_ovk_open(s, NULL, &voice) == e && voice.count == 7);
        CHECK(rl_gameexe_parse(s, NULL, NULL) == RL_ERR_INVALID_ARG);
        CHECK(rl_g00_decode(s, NULL, NULL, NULL) == RL_ERR_INVALID_ARG);
        CHECK(rl_nwa_decode(s, NULL, NULL, NULL) == RL_ERR_INVALID_ARG);
        CHECK(rl_seen_extract_with_mask(s, mask, NULL, NULL, NULL) == RL_ERR_INVALID_ARG);
        CHECK(rl_seen_extract(s, NULL, NULL, NULL) == RL_ERR_INVALID_ARG);
        CHECK(rl_seen_open(s, NULL) == RL_ERR_INVALID_ARG);
        CHECK(rl_ovk_open(s, NULL, NULL) == RL_ERR_INVALID_ARG);
    }
    rl_image_free(NULL);
    rl_audio_free(NULL);
    rl_buffer_free(NULL);
    rl_gameexe_free(NULL);
    rl_ovk_free(NULL);
    uint8_t pixels[] = {0, 1, 0, 1, 0, 12, 0, 0, 0, 3, 0, 0, 0, 1, 1, 2, 3};
    uint8_t sound[48] = {1, 0, 16, 0, 68, 172, 0, 0, 255, 255, 255, 255};
    sound[20] = 4;
    uint8_t scene[474] = {208, 1, 0, 0, 18, 39};
    scene[32] = 208;
    scene[33] = 1;
    scene[36] = 1;
    scene[40] = 10;
    scene[472] = 1;
    rl_slice_t p = {pixels, sizeof pixels}, a = {sound, sizeof sound}, b = {scene, sizeof scene};
    stats state = {0};
    rl_alloc_t allocator = {allocate, resize, release, &state};
    for (size_t i = 0; i < 2; ++i) {
        state.allowed = i;
        CHECK(rl_g00_decode(p, NULL, &allocator, &image) == RL_ERR_OUT_OF_MEMORY);
        CHECK(state.live == 0 && image.width == 7);
        state.allowed = i;
        CHECK(rl_seen_extract_with_mask(b, mask, NULL, &allocator, &code) == RL_ERR_OUT_OF_MEMORY);
        CHECK(state.live == 0 && code.size == 7);
        state.allowed = i;
        CHECK(rl_seen_extract_with_provider(b, supply, &mask, NULL, &allocator, &code) ==
              RL_ERR_OUT_OF_MEMORY);
        CHECK(state.live == 0 && code.size == 7);
    }
    state.allowed = 2;
    rl_buffer_t decoded = {0};
    CHECK(rl_seen_extract_with_provider(b, supply, &mask, NULL, &allocator, &decoded) == RL_OK);
    CHECK(state.live == 1 && decoded.size == 1);
    rl_buffer_free(&decoded);
    CHECK(!state.live);
    state.allowed = 0;
    CHECK(rl_nwa_decode(a, NULL, &allocator, &audio) == RL_ERR_OUT_OF_MEMORY);
    CHECK(state.live == 0 && audio.sample_count == 7);
    state.allowed = 12;
    scene[472] = 0; /* A back-reference needs two bytes. Only one remains. */
    CHECK(rl_seen_extract_with_provider(b, supply, &mask, NULL, &allocator, &code) ==
          RL_ERR_TRUNCATED);
    CHECK(!state.live && !code.data && code.size == 7);
    CHECK(rl_seen_extract_with_mask(b, mask, NULL, &allocator, &code) == RL_ERR_TRUNCATED);
    CHECK(!state.live && !code.data && code.size == 7);
    pixels[13] = 0;
    CHECK(rl_g00_decode(p, NULL, &allocator, &image) != RL_OK && image.width == 7 && !state.live);
    sound[0] = 3;
    CHECK(rl_nwa_decode(a, NULL, &allocator, &audio) != RL_OK && audio.sample_count == 7 &&
          !state.live);
    sound[0] = 1;
    CHECK(rl_nwa_decode(a, NULL, &allocator, &audio) == RL_OK && state.live == 1);
    rl_audio_free(&audio);
    CHECK(!state.live);
    rl_limits_t limits = rl_default_limits();
    limits.struct_size = 0;
    CHECK(rl_g00_decode(p, &limits, NULL, &image) == RL_ERR_INVALID_ARG);
    CHECK(rl_nwa_decode(a, &limits, NULL, &audio) == RL_ERR_INVALID_ARG);
    CHECK(rl_seen_extract_with_mask(b, mask, &limits, NULL, &code) == RL_ERR_INVALID_ARG);
    return 0;
}
