#include "visuald.h"
#include <stdlib.h>

static void *fail_alloc(void *user, size_t bytes) {
    unsigned *remaining = user;
    if (!*remaining) return NULL;
    --*remaining;
    return malloc(bytes);
}
static void *fail_realloc(void *user, void *ptr, size_t bytes) {
    unsigned *remaining = user;
    if (!*remaining) return NULL;
    --*remaining;
    return realloc(ptr, bytes);
}
static void release(void *user, void *ptr) {
    (void)user;
    free(ptr);
}

/* Only the synthetic literal, mask bytes and allocation schedule vary. */
static void synthetic_entry(uint8_t literal, uint8_t seed, unsigned remaining) {
    uint8_t bytes[RL_SEEN_MASK_SIZE] = {0};
    bytes[8] = seed;
    bytes[9] = (uint8_t)(seed + 1u);
    uint8_t entry[474] = {208, 1, 0, 0, 18, 39};
    entry[32] = 208;
    entry[33] = 1;
    entry[36] = 1;
    entry[40] = 10;
    entry[464] = 10;
    entry[468] = 1;
    entry[472] = bytes[8] ^ 1;
    entry[473] = bytes[9] ^ literal;
    rl_alloc_t alloc = {fail_alloc, fail_realloc, release, &remaining};
    rl_buffer_t out = {0};
    rl_slice_t raw = {entry, sizeof entry}, mask = {bytes, sizeof bytes};
    rl_limits_t limits = rl_default_limits();
    limits.max_alloc_bytes = 3;
    rl_result_t expected = remaining < 2 ? RL_ERR_OUT_OF_MEMORY : RL_OK;
    rl_result_t result = rl_seen_extract_with_mask(raw, mask, &limits, &alloc, &out);
    if (result != expected || (result == RL_OK && (out.size != 1 || out.data[0] != literal)))
        abort();
    rl_buffer_free(&out);
}

static void synthetic_lookup(uint8_t input) {
    uint8_t text[] = "#K=0";
    text[3] = (uint8_t)('0' + input % 10u);
    rl_slice_t source = {text, sizeof text - 1}, key = {0}, value = {0}, found = {0};
    rl_gameexe_t cfg = {0};
    if (rl_gameexe_parse(source, NULL, &cfg) != RL_OK) return;
    if (rl_gameexe_count(&cfg) != 1 || rl_gameexe_entry(&cfg, 0, &key, &value) != RL_OK ||
        rl_gameexe_find(&cfg, key, &found) != RL_OK || found.size != 1 || value.size != 1 ||
        value.data[0] != text[3] || found.data[0] != text[3])
        abort();
    rl_gameexe_free(&cfg);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size) synthetic_lookup(data[0]);
    if (size >= 3) synthetic_entry(data[0], data[1], data[2] % 3u);
    rl_slice_t s = {data, size};
    rl_limits_t lim = rl_default_limits();
    lim.max_alloc_bytes = 1048576;
    rl_gameexe_t g = {0};
    rl_image_t im = {0};
    rl_audio_t a = {0};
    rl_seen_t seen = {0};
    rl_buffer_t buf = {0};
    rl_ovk_t voice = {0};
    rl_gameexe_parse(s, NULL, &g);
    rl_gameexe_free(&g);
    rl_g00_decode(s, &lim, NULL, &im);
    rl_image_free(&im);
    if (size >= 2) {
        rl_limits_t small = lim;
        small.max_alloc_bytes = data[size - 1];
        small.max_image_dim = 1u + data[size - 2];
        rl_g00_decode(s, &small, NULL, &im);
        rl_image_free(&im);
    }
    rl_nwa_decode(s, &lim, NULL, &a);
    rl_audio_free(&a);
    rl_seen_open(s, &seen);
    const uint8_t synthetic[RL_SEEN_MASK_SIZE] = {3, 5, 7, 11, 13, 17, 19, 23, 29, 31};
    rl_slice_t mask = {synthetic, sizeof synthetic};
    rl_seen_extract_with_mask(s, mask, &lim, NULL, &buf);
    rl_buffer_free(&buf);
    if (size) {
        mask.size = data[0]; /* Synthetic short mask, including zero length. */
        rl_seen_extract_with_mask(s, mask, &lim, NULL, &buf);
        rl_buffer_free(&buf);
    }
    rl_ovk_open(s, NULL, &voice);
    rl_ovk_free(&voice);
    return 0;
}
