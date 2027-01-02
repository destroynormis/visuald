#include "internal.h"

typedef struct {
    uint16_t ch, bps;
    uint32_t rate, level, rle, blocks, bytes, packed, samples, step, last;
} header;

static rl_result_t parse(rl_slice_t s, header *h) {
    if (!s.data && s.size) return RL_ERR_INVALID_ARG;
    if (s.size < 44) return RL_ERR_TRUNCATED;
    visuald_reader r = {s.data, s.size, 0};
    visuald_read_u16_le(&r, &h->ch);
    visuald_read_u16_le(&r, &h->bps);
    visuald_read_u32_le(&r, &h->rate);
    visuald_read_u32_le(&r, &h->level);
    visuald_read_u32_le(&r, &h->rle);
    visuald_read_u32_le(&r, &h->blocks);
    visuald_read_u32_le(&r, &h->bytes);
    visuald_read_u32_le(&r, &h->packed);
    visuald_read_u32_le(&r, &h->samples);
    visuald_read_u32_le(&r, &h->step);
    visuald_read_u32_le(&r, &h->last);
    if ((h->ch != 1 && h->ch != 2) || !h->rate || !h->bytes) return RL_ERR_BAD_FORMAT;
    if (h->bps != 8 && h->bps != 16) return RL_ERR_UNSUPPORTED;
    if (h->level == UINT32_MAX) {
        if (h->bytes > s.size - 44) return RL_ERR_TRUNCATED;
        h->samples = h->bytes / (h->bps / 8u);
    } else {
        if (h->level > 5 || h->rle > 1) return RL_ERR_UNSUPPORTED;
        if (h->packed > s.size) return RL_ERR_TRUNCATED;
        if (h->packed < 44 || !h->blocks || h->blocks > (h->packed - 44) / 4 || h->step % h->ch ||
            h->last % h->ch || !h->step || !h->last || h->last > h->step ||
            (uint64_t)h->step * (h->blocks - 1) + h->last != h->samples)
            return RL_ERR_BAD_FORMAT;
        r.pos = 44;
        size_t prev = 44 + (size_t)h->blocks * 4;
        for (size_t i = 0; i < h->blocks; ++i) {
            uint32_t off;
            if (!visuald_read_u32_le(&r, &off) || off < prev || off >= h->packed)
                return RL_ERR_BAD_FORMAT;
            prev = (size_t)off + 1;
        }
    }
    if (h->samples % h->ch || (uint64_t)h->samples * (h->bps / 8u) != h->bytes)
        return RL_ERR_BAD_FORMAT;
    return RL_OK;
}
rl_result_t rl_nwa_probe(rl_slice_t s, uint16_t *ch, uint32_t *rate, uint32_t *frames) {
    header h = {0};
    if (!ch || !rate || !frames) return RL_ERR_INVALID_ARG;
    rl_result_t e = parse(s, &h);
    if (e != RL_OK) return e;
    *ch = h.ch;
    *rate = h.rate;
    *frames = h.samples / h.ch;
    return RL_OK;
}
typedef struct {
    visuald_reader r;
    unsigned bits, left;
} stream;
static bool take(stream *st, unsigned width, unsigned *v) {
    if (st->left < width) {
        uint8_t byte;
        if (!visuald_read_u8(&st->r, &byte)) return false;
        st->bits |= (unsigned)byte << st->left;
        st->left += 8;
    }
    *v = st->bits & ((1u << width) - 1);
    st->bits >>= width;
    st->left -= width;
    return true;
}
static int16_t pcm(unsigned v, unsigned bps) {
    unsigned word = bps == 8 ? (v & 255u) << 8 : v & 65535u;
    return (int16_t)((int32_t)(word ^ 32768u) - 32768);
}
static bool seed(visuald_reader *r, unsigned bps, unsigned *v) {
    if (bps == 8) {
        uint8_t b;
        if (!visuald_read_u8(r, &b)) return false;
        *v = b;
    } else {
        uint16_t w;
        if (!visuald_read_u16_le(r, &w)) return false;
        *v = w;
    }
    return true;
}
static rl_result_t block(visuald_reader r, const header *h, int16_t *dest, size_t count) {
    unsigned state[2] = {0}, run = 0;
    for (size_t c = 0; c < h->ch; ++c)
        if (!seed(&r, h->bps, &state[c])) return RL_ERR_TRUNCATED;
    stream st = {r, 0, 0};
    for (size_t i = 0; i < count; ++i) {
        unsigned *value = &state[i % h->ch];
        if (run)
            --run;
        else {
            unsigned exp, reset = 0;
            if (!take(&st, 3, &exp)) return RL_ERR_TRUNCATED;
            if (exp == 7 && !take(&st, 1, &reset)) return RL_ERR_TRUNCATED;
            if (reset)
                *value = 0;
            else if (exp) {
                unsigned width, shift, m;
                if (h->level < 3) {
                    width = (exp == 7 ? 8u : 5u) - h->level;
                    shift = 2 + exp + h->level;
                } else {
                    width = exp == 7 ? 8u : h->level + 3;
                    shift = exp == 7 ? 9u : 1 + exp;
                }
                if (!take(&st, width, &m)) return RL_ERR_TRUNCATED;
                unsigned sign = 1u << (width - 1), delta = (m & (sign - 1)) << shift;
                *value += (m & sign) ? 0u - delta : delta;
            } else if (h->rle) {
                /* Run counts additional interleaved samples, without a bias. */
                if (!take(&st, 1, &run)) return RL_ERR_TRUNCATED;
                if (run && !take(&st, 2, &run)) return RL_ERR_TRUNCATED;
                if (run == 3 && !take(&st, 8, &run)) return RL_ERR_TRUNCATED;
                if (run >= count - i) return RL_ERR_BAD_FORMAT;
            }
        }
        dest[i] = pcm(*value, h->bps);
    }
    return RL_OK;
}
void rl_audio_free(rl_audio_t *a) {
    if (!a) return;
    if (a->pcm) a->alloc.free(a->alloc.user, a->pcm);
    memset(a, 0, sizeof *a);
}
rl_result_t rl_nwa_decode(rl_slice_t s, const rl_limits_t *limits, const rl_alloc_t *alloc,
                          rl_audio_t *out) {
    rl_audio_t a = {0};
    if (!out || !rl_allocator(alloc, &a.alloc) || (limits && limits->struct_size < sizeof *limits))
        return RL_ERR_INVALID_ARG;
    header h = {0};
    rl_result_t e = parse(s, &h);
    if (e != RL_OK) return e;
    size_t n, limit = limits ? limits->max_alloc_bytes : rl_default_limits().max_alloc_bytes;
    if (!visuald_size_mul(h.samples, sizeof *a.pcm, &n) || n > limit) return RL_ERR_OVERFLOW;
    a.pcm = a.alloc.alloc(a.alloc.user, n);
    if (!a.pcm) return RL_ERR_OUT_OF_MEMORY;
    a.channels = h.ch;
    a.bits_per_sample = 16;
    a.sample_rate = h.rate;
    a.frame_count = h.samples / h.ch;
    a.sample_count = h.samples;
    visuald_reader r = {s.data, s.size, 44};
    if (h.level == UINT32_MAX) {
        for (size_t i = 0; i < h.samples; ++i) {
            unsigned sample = 0;
            if (!seed(&r, h.bps, &sample)) {
                rl_audio_free(&a);
                return RL_ERR_TRUNCATED;
            }
            a.pcm[i] = pcm(sample, h.bps);
        }
    } else {
        uint32_t off = 0;
        visuald_read_u32_le(&r, &off);
        for (size_t i = 0; i < h.blocks; ++i) {
            uint32_t end = h.packed;
            bool last = i + 1 == h.blocks;
            if (!last) visuald_read_u32_le(&r, &end);
            visuald_reader part = {s.data + off, end - off, 0};
            e = block(part, &h, a.pcm + i * h.step, last ? h.last : h.step);
            if (e != RL_OK) {
                rl_audio_free(&a);
                return e;
            }
            off = end;
        }
    }
    *out = a;
    return RL_OK;
}
