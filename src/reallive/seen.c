#include "internal.h"

rl_result_t rl_seen_get_raw(const rl_seen_t *a, uint32_t id, rl_slice_t *out) {
    if (!a || !out || id >= 10000 || !a->src.data) return RL_ERR_INVALID_ARG;
    visuald_reader r = {a->src.data, a->src.size, id * 8u};
    uint32_t off, len;
    if (!visuald_read_u32_le(&r, &off) || !visuald_read_u32_le(&r, &len)) return RL_ERR_TRUNCATED;
    if (!len && !off) return RL_ERR_NOT_FOUND;
    if (!len || off < 80000 || !visuald_range_fits(r.size, off, len)) return RL_ERR_BAD_FORMAT;
    out->data = r.data + off;
    out->size = len;
    return RL_OK;
}
rl_result_t rl_seen_open(rl_slice_t s, rl_seen_t *out) {
    if (!out || (!s.data && s.size)) return RL_ERR_INVALID_ARG;
    if (s.size >= 4 && !memcmp(s.data, "PACL", 4)) return RL_ERR_BAD_FORMAT;
    if (s.size < 80000) return RL_ERR_TRUNCATED;
    rl_seen_t a = {s};
    for (uint32_t i = 0; i < 10000; ++i) {
        rl_slice_t entry;
        rl_result_t e = rl_seen_get_raw(&a, i, &entry);
        if (e != RL_OK && e != RL_ERR_NOT_FOUND) return e;
    }
    *out = a;
    return RL_OK;
}
static bool valid_args(rl_slice_t s, const rl_limits_t *l, const rl_alloc_t *alloc,
                       rl_buffer_t *out, rl_alloc_t *checked) {
    return out && (s.data || !s.size) && (!l || l->struct_size >= sizeof *l) &&
           rl_allocator(alloc, checked);
}
rl_result_t rl_seen_extract(rl_slice_t s, const rl_limits_t *l, const rl_alloc_t *alloc,
                            rl_buffer_t *out) {
    rl_alloc_t checked;
    return valid_args(s, l, alloc, out, &checked) ? RL_ERR_UNSUPPORTED : RL_ERR_INVALID_ARG;
}

rl_result_t rl_seen_extract_with_provider(rl_slice_t s, rl_seen_provider_t provider, void *user,
                                          const rl_limits_t *l, const rl_alloc_t *alloc,
                                          rl_buffer_t *out) {
    rl_alloc_t checked;
    if (!valid_args(s, l, alloc, out, &checked)) return RL_ERR_INVALID_ARG;
    if (!provider) return RL_ERR_SOURCE_MISSING;
    uint8_t bytes[RL_SEEN_MASK_SIZE + 1u] = {0};
    size_t count = 0;
    rl_result_t result = provider(user, bytes, sizeof bytes, &count);
    if (result != RL_OK) return result;
    if (count != RL_SEEN_MASK_SIZE) return RL_ERR_SOURCE_SIZE;
    rl_slice_t mask = {bytes, count};
    return rl_seen_extract_with_mask(s, mask, l, &checked, out);
}

rl_result_t rl_seen_extract_with_mask(rl_slice_t s, rl_slice_t mask, const rl_limits_t *l,
                                      const rl_alloc_t *alloc, rl_buffer_t *out) {
    rl_buffer_t b = {0};
    if (!mask.data || mask.size != RL_SEEN_MASK_SIZE || !valid_args(s, l, alloc, out, &b.alloc))
        return RL_ERR_INVALID_ARG;
    visuald_reader r = {s.data, s.size, 0};
    uint32_t head, ver, off, len, packed;
    if (!visuald_read_u32_le(&r, &head) || !visuald_read_u32_le(&r, &ver)) return RL_ERR_TRUNCATED;
    if (head != 464) return RL_ERR_BAD_FORMAT;
    if (ver != 10002) return RL_ERR_UNSUPPORTED;
    r.pos = 32;
    if (!visuald_read_u32_le(&r, &off) || !visuald_read_u32_le(&r, &len) ||
        !visuald_read_u32_le(&r, &packed))
        return RL_ERR_TRUNCATED;
    if (off < head || packed <= 8 || !len) return RL_ERR_BAD_FORMAT;
    if (off > s.size || packed > s.size - off) return RL_ERR_TRUNCATED;
    size_t limit = l ? l->max_alloc_bytes : rl_default_limits().max_alloc_bytes;
    size_t payload = packed - 8u;
    if (len > limit || payload > limit - len) return RL_ERR_OVERFLOW;
    uint8_t *tmp = b.alloc.alloc(b.alloc.user, payload);
    if (!tmp) return RL_ERR_OUT_OF_MEMORY;
    for (size_t i = 8; i < packed; ++i)
        tmp[i - 8] = s.data[off + i] ^ mask.data[i % RL_SEEN_MASK_SIZE];
    b.data = b.alloc.alloc(b.alloc.user, len);
    b.size = len;
    visuald_reader input = {tmp, payload, 0};
    rl_result_t e = b.data ? rl_unpack(input, b.data, len, 1) : RL_ERR_OUT_OF_MEMORY;
    b.alloc.free(b.alloc.user, tmp);
    if (e == RL_OK)
        *out = b;
    else
        rl_buffer_free(&b);
    return e;
}
