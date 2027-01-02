#include <visuald/reallive.h>
#include <string.h>
#include "test.h"
static int ordered_entries(void) {
    /* Signature-only synthetic payloads; the repeated ID has different bytes. */
    uint8_t p[68] = {3, 0, 0, 0, 5,  0, 0,  0, 52, 0, 0, 0, 47, 0, 0, 0, 0, 0,
                     0, 0, 6, 0, 0,  0, 57, 0, 0,  0, 9, 0, 0,  0, 0, 0, 0, 0,
                     5, 0, 0, 0, 63, 0, 0,  0, 47, 0, 0, 0, 0,  0, 0, 0};
    memcpy(p + 52, "OggS\x11", 5);
    memcpy(p + 57, "OggS\x22\x33", 6);
    memcpy(p + 63, "OggS\x44", 5);
    rl_slice_t s = {p, sizeof p}, entry;
    rl_ovk_t a = {0};
    uint32_t id;

    CHECK(rl_ovk_open(s, NULL, &a) == RL_OK);
    CHECK(rl_ovk_count(&a) == 3);
    CHECK(rl_ovk_entry(&a, 0, &id, &entry) == RL_OK);
    CHECK(id == 47 && entry.data == p + 52 && entry.size == 5);
    CHECK(rl_ovk_entry(&a, 1, &id, &entry) == RL_OK);
    CHECK(id == 9 && entry.data == p + 57 && entry.size == 6);
    CHECK(rl_ovk_entry(&a, 2, &id, &entry) == RL_OK);
    CHECK(id == 47 && entry.data == p + 63 && entry.size == 5);
    CHECK(rl_ovk_find(&a, 47, &entry) == RL_OK);
    CHECK(entry.data == p + 52 && entry.size == 5 && entry.data[4] == 0x11);
    CHECK(rl_ovk_find(&a, 9, &entry) == RL_OK && entry.data == p + 57 && entry.size == 6);
    rl_ovk_free(&a);
    /* Validate the final entry before exposing any entries. */
    p[63] = 'X';
    CHECK(rl_ovk_open(s, NULL, &a) == RL_ERR_BAD_FORMAT);
    CHECK(rl_ovk_count(&a) == 0 && !a.src.data);
    return 0;
}

int main(void) {
    CHECK(ordered_entries() == 0);
    uint8_t p[24] = {1, 0, 0, 0, 4, 0, 0, 0, 20, 0, 0, 0, 47};
    memcpy(p + 20, "OggS", 4);
    rl_slice_t s = {p, sizeof p}, entry;
    rl_ovk_t a = {0};
    CHECK(rl_ovk_open(s, NULL, &a) == RL_OK);
    CHECK(rl_ovk_find(&a, 47, &entry) == RL_OK && entry.data == p + 20);
    CHECK(rl_ovk_find(&a, 48, &entry) == RL_ERR_NOT_FOUND);
    rl_ovk_free(&a);
    for (s.size = 0; s.size < sizeof p; ++s.size) CHECK(rl_ovk_open(s, NULL, &a) != RL_OK);
    p[20] = 0;
    CHECK(rl_ovk_open(s, NULL, &a) == RL_ERR_BAD_FORMAT);
    memset(p, 255, 4);
    CHECK(rl_ovk_open(s, NULL, &a) == RL_ERR_BAD_FORMAT);
    return 0;
}
