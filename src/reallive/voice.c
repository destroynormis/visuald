#include "internal.h"
size_t rl_ovk_count(const rl_ovk_t *a) { return a ? a->count : 0; }
void rl_ovk_free(rl_ovk_t *a) {
    if (a) memset(a, 0, sizeof *a);
}
static rl_result_t entry_at(const rl_ovk_t *a, size_t i, uint32_t *id, rl_slice_t *out) {
    if (!a || !out || !id || !a->src.data) return RL_ERR_INVALID_ARG;
    if (i >= a->count) return RL_ERR_NOT_FOUND;
    if (a->src.size < 4 || a->count > (a->src.size - 4) / 16) return RL_ERR_BAD_FORMAT;
    visuald_reader r = {a->src.data, a->src.size, 4 + i * 16};
    uint32_t len, off, key;
    if (!visuald_read_u32_le(&r, &len) || !visuald_read_u32_le(&r, &off) ||
        !visuald_read_u32_le(&r, &key))
        return RL_ERR_TRUNCATED;
    if (off < 4 + a->count * 16 || !visuald_range_fits(r.size, off, len) || len < 4 ||
        memcmp(r.data + off, "OggS", 4))
        return RL_ERR_BAD_FORMAT;
    *id = key;
    out->data = r.data + off;
    out->size = len;
    return RL_OK;
}
rl_result_t rl_ovk_entry(const rl_ovk_t *a, size_t i, uint32_t *id, rl_slice_t *out) {
    return entry_at(a, i, id, out);
}
rl_result_t rl_ovk_open(rl_slice_t s, const rl_alloc_t *alloc, rl_ovk_t *out) {
    rl_alloc_t checked;
    if (!out || !rl_allocator(alloc, &checked) || (!s.data && s.size)) return RL_ERR_INVALID_ARG;
    visuald_reader r = {s.data, s.size, 0};
    uint32_t count;
    if (!visuald_read_u32_le(&r, &count)) return RL_ERR_TRUNCATED;
    if (!count || count > (s.size - 4) / 16) return RL_ERR_BAD_FORMAT;
    rl_ovk_t a = {s, count};
    for (size_t i = 0; i < count; ++i) {
        uint32_t id;
        rl_slice_t entry;
        rl_result_t e = entry_at(&a, i, &id, &entry);
        if (e != RL_OK) return e;
    }
    *out = a;
    return RL_OK;
}
rl_result_t rl_ovk_find(const rl_ovk_t *a, uint32_t key, rl_slice_t *out) {
    if (!a || !out) return RL_ERR_INVALID_ARG;
    for (size_t i = 0; i < a->count; ++i) {
        uint32_t id;
        rl_slice_t entry;
        rl_result_t e = entry_at(a, i, &id, &entry);
        if (e != RL_OK) return e;
        if (key == id) {
            *out = entry;
            return RL_OK;
        }
    }
    return RL_ERR_NOT_FOUND;
}
