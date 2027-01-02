#include "internal.h"

static bool space(uint8_t c) { return c == ' ' || c == '\t'; }

/* Count first, then populate pointers into the owned text. */
static rl_result_t scan(rl_slice_t s, rl_pair_t *pairs, size_t *count) {
    size_t n = 0, pos = 0;
    while (pos < s.size) {
        size_t first = pos;
        while (pos < s.size && s.data[pos] != '\n' && s.data[pos] != '\r') ++pos;
        size_t end = pos;
        if (pos < s.size) ++pos;
        while (first < end && space(s.data[first])) ++first;
        if (first == end || s.data[first] != '#') continue;
        size_t eq = first;
        while (eq < end && s.data[eq] != '=') ++eq;
        if (eq == end) return RL_ERR_BAD_FORMAT;
        size_t key_end = eq, value = eq + 1;
        while (key_end > first && space(s.data[key_end - 1])) --key_end;
        if (key_end - first < 2) return RL_ERR_BAD_FORMAT;
        while (value < end && space(s.data[value])) ++value;
        while (end > value && space(s.data[end - 1])) --end;
        if (pairs) {
            pairs[n].key.data = s.data + first;
            pairs[n].key.size = key_end - first;
            pairs[n].value.data = s.data + value;
            pairs[n].value.size = end - value;
        }
        ++n;
    }
    *count = n;
    return n ? RL_OK : RL_ERR_BAD_FORMAT;
}
void rl_gameexe_free(rl_gameexe_t *g) {
    if (!g) return;
    if (g->pairs) g->alloc.free(g->alloc.user, g->pairs);
    if (g->text) g->alloc.free(g->alloc.user, g->text);
    memset(g, 0, sizeof *g);
}
rl_result_t rl_gameexe_parse(rl_slice_t s, const rl_alloc_t *a, rl_gameexe_t *out) {
    rl_gameexe_t g = {0};
    if (!out || (!s.data && s.size) || !rl_allocator(a, &g.alloc)) return RL_ERR_INVALID_ARG;
    if (!s.size) return RL_ERR_TRUNCATED;
    size_t limit = rl_default_limits().max_alloc_bytes, bytes;
    if (s.size > limit) return RL_ERR_OVERFLOW;
    if (s.size >= 3 && !memcmp(s.data, "\xef\xbb\xbf", 3)) {
        s.data += 3;
        s.size -= 3;
    }
    if (memchr(s.data, 0, s.size)) return RL_ERR_BAD_FORMAT;
    rl_result_t err = scan(s, NULL, &g.count);
    if (err != RL_OK) return err;
    if (!visuald_size_mul(g.count, sizeof *g.pairs, &bytes) || bytes > limit - s.size)
        return RL_ERR_OVERFLOW;
    g.text = g.alloc.alloc(g.alloc.user, s.size);
    if (!g.text) return RL_ERR_OUT_OF_MEMORY;
    g.pairs = g.alloc.alloc(g.alloc.user, bytes);
    if (!g.pairs) {
        rl_gameexe_free(&g);
        return RL_ERR_OUT_OF_MEMORY;
    }
    memcpy(g.text, s.data, s.size);
    s.data = g.text;
    err = scan(s, g.pairs, &g.count);
    if (err != RL_OK) {
        rl_gameexe_free(&g);
        return err;
    }
    *out = g;
    return RL_OK;
}
size_t rl_gameexe_count(const rl_gameexe_t *g) { return g ? g->count : 0; }
rl_result_t rl_gameexe_entry(const rl_gameexe_t *g, size_t i, rl_slice_t *k, rl_slice_t *v) {
    if (!g || !k || !v) return RL_ERR_INVALID_ARG;
    if (i >= g->count) return RL_ERR_NOT_FOUND;
    *k = g->pairs[i].key;
    *v = g->pairs[i].value;
    return RL_OK;
}
rl_result_t rl_gameexe_find(const rl_gameexe_t *g, rl_slice_t key, rl_slice_t *v) {
    if (!g || (!key.data && key.size) || !v) return RL_ERR_INVALID_ARG;
    if (!key.size) return RL_ERR_NOT_FOUND;
    for (size_t i = 0; i < g->count; ++i) {
        rl_slice_t k = g->pairs[i].key;
        if (k.size == key.size && !memcmp(k.data, key.data, k.size)) {
            *v = g->pairs[i].value;
            return RL_OK;
        }
    }
    return RL_ERR_NOT_FOUND;
}
