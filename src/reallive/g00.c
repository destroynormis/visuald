#include "internal.h"

rl_result_t rl_g00_probe(rl_slice_t s, uint8_t *t, uint32_t *w, uint32_t *h) {
    if (!t || !w || !h || (!s.data && s.size)) return RL_ERR_INVALID_ARG;
    if (s.size < 5) return RL_ERR_TRUNCATED;
    if (*s.data > 2) return RL_ERR_UNSUPPORTED;
    uint16_t x = 0, y = 0;
    visuald_reader r = {s.data, s.size, 1};
    visuald_read_u16_le(&r, &x);
    visuald_read_u16_le(&r, &y);
    if (!x || !y) return RL_ERR_BAD_FORMAT;
    *w = x;
    *h = y;
    *t = *s.data;
    return RL_OK;
}
void rl_image_free(rl_image_t *im) {
    if (!im) return;
    if (im->rgba) im->alloc.free(im->alloc.user, im->rgba);
    if (im->regions) im->alloc.free(im->alloc.user, im->regions);
    memset(im, 0, sizeof *im);
}
static void pixel(uint8_t *out, const uint8_t *in, bool alpha) {
    out[0] = in[2];
    out[1] = in[1];
    out[2] = in[0];
    out[3] = alpha ? in[3] : 255;
}
/* Only completed, positive-length blocks enter this offset-sorted index. */
typedef struct {
    uint32_t offset, length, region;
} g00_block_t;

static rl_result_t duplicate_region(rl_image_t *im, size_t dst, const g00_block_t *blocks,
                                    size_t count, uint32_t offset, uint32_t length) {
    size_t lo = 0, hi = count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (blocks[mid].offset < offset)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo == count || blocks[lo].offset != offset || blocks[lo].length != length)
        return RL_ERR_BAD_FORMAT;
    const rl_g00_region_t *a = im->regions + blocks[lo].region;
    const rl_g00_region_t *b = im->regions + dst;
    if (a->x != b->x || a->y != b->y || a->width != b->width || a->height != b->height ||
        a->origin_x != b->origin_x || a->origin_y != b->origin_y)
        return RL_ERR_UNSUPPORTED;
    /* The two independent RGBA spans were sized and checked in decode(). */
    memcpy(im->rgba + b->pixel_offset, im->rgba + a->pixel_offset,
           (size_t)b->width * b->height * 4);
    return RL_OK;
}

static rl_result_t render(rl_image_t *im, visuald_reader raw, g00_block_t *blocks) {
    size_t pixels = im->rgba_size / 4;
    if (!im->type) {
        for (size_t i = 0; i < pixels; ++i) pixel(im->rgba + 4 * i, raw.data + 3 * i, false);
    } else if (im->type == 1) {
        uint16_t n;
        if (!visuald_read_u16_le(&raw, &n) || !n || n > 256 || !visuald_has(&raw, n * 4u + pixels))
            return RL_ERR_BAD_FORMAT;
        for (size_t i = 0; i < pixels; ++i) {
            unsigned k = raw.data[2 + n * 4u + i];
            if (k >= n) return RL_ERR_BAD_FORMAT;
            pixel(im->rgba + 4 * i, raw.data + 2 + 4 * k, true);
        }
    } else {
        uint32_t count;
        if (!visuald_read_u32_le(&raw, &count) || count != im->region_count)
            return RL_ERR_BAD_FORMAT;
        size_t previous = 4 + im->region_count * 8, used = 0;
        for (size_t i = 0; i < count; ++i) {
            const rl_g00_region_t *g = im->regions + i;
            uint32_t off, len;
            if (!visuald_read_u32_le(&raw, &off) || !visuald_read_u32_le(&raw, &len))
                return RL_ERR_TRUNCATED;
            if (!len) continue;
            if (len > INT32_MAX) {
                rl_result_t e = duplicate_region(im, i, blocks, used, off, 0u - len);
                if (e != RL_OK) return e;
                continue;
            }
            if (off < previous || !visuald_range_fits(raw.size, off, len) || len < 116)
                return RL_ERR_BAD_FORMAT;
            previous = (size_t)off + len;
            visuald_reader b = {raw.data + off, len, 116};
            uint16_t tiles = 0;
            if (b.data[0] != 1) return RL_ERR_UNSUPPORTED;
            b.pos = 2;
            if (!visuald_read_u16_le(&b, &tiles)) return RL_ERR_TRUNCATED;
            b.pos = 116;
            for (unsigned t = 0; t < tiles; ++t) {
                uint16_t x = 0, y = 0, w = 0, h = 0;
                if (!visuald_has(&b, 92)) return RL_ERR_TRUNCATED;
                visuald_read_u16_le(&b, &x);
                visuald_read_u16_le(&b, &y);
                b.pos += 2;
                visuald_read_u16_le(&b, &w);
                visuald_read_u16_le(&b, &h);
                b.pos += 82;
                if (x > g->width || w > g->width - x || y > g->height || h > g->height - y)
                    return RL_ERR_BAD_FORMAT;
                if (!w || !h) continue;
                if (!visuald_has(&b, (size_t)w * h * 4)) return RL_ERR_TRUNCATED;
                for (size_t row = 0; row < h; ++row) {
                    size_t dst = g->pixel_offset + 4 * ((row + y) * g->width + x);
                    for (size_t col = 0; col < w; ++col, b.pos += 4)
                        pixel(im->rgba + dst + 4 * col, b.data + b.pos, true);
                }
            }
            if (b.pos != b.size) return RL_ERR_BAD_FORMAT;
            blocks[used].offset = off;
            blocks[used].length = len;
            blocks[used].region = (uint32_t)i;
            ++used;
        }
    }
    return RL_OK;
}
static rl_result_t decode(rl_slice_t s, rl_limits_t lim, rl_image_t *im) {
    rl_result_t err = rl_g00_probe(s, &im->type, &im->width, &im->height);
    if (err != RL_OK) return err;
    size_t budget = lim.max_alloc_bytes;
    if (im->width > lim.max_image_dim || im->height > lim.max_image_dim) return RL_ERR_OVERFLOW;
    visuald_reader r = {s.data, s.size, 5};
    if (im->type == 2) {
        uint32_t n;
        if (!visuald_read_u32_le(&r, &n)) return RL_ERR_TRUNCATED;
        if (!n || n > (s.size - r.pos) / 24) return RL_ERR_BAD_FORMAT;
        size_t bytes;
        if (!visuald_size_mul(n, sizeof *im->regions, &bytes) || bytes > budget)
            return RL_ERR_OVERFLOW;
        budget -= bytes;
        im->regions = im->alloc.alloc(im->alloc.user, bytes);
        if (!im->regions) return RL_ERR_OUT_OF_MEMORY;
        im->region_count = n;
        for (size_t i = 0; i < n; ++i) {
            rl_g00_region_t *g = im->regions + i;
            uint32_t right = 0, bottom = 0;
            visuald_read_u32_le(&r, &g->x);
            visuald_read_u32_le(&r, &g->y);
            visuald_read_u32_le(&r, &right);
            visuald_read_u32_le(&r, &bottom);
            visuald_read_i32_le(&r, &g->origin_x);
            visuald_read_i32_le(&r, &g->origin_y);
            if (right < g->x || bottom < g->y || right >= im->width || bottom >= im->height)
                return RL_ERR_BAD_FORMAT;
            g->width = right - g->x + 1;
            g->height = bottom - g->y + 1;
            g->pixel_offset = (uint32_t)im->rgba_size;
            size_t area = (size_t)g->width * g->height;
            if (!visuald_size_mul(area, 4, &bytes) ||
                !visuald_size_add(im->rgba_size, bytes, &im->rgba_size) ||
                im->rgba_size > UINT32_MAX)
                return RL_ERR_OVERFLOW;
        }
    } else {
        size_t pixels;
        if (!visuald_size_mul(im->width, im->height, &pixels) ||
            !visuald_size_mul(pixels, 4, &im->rgba_size))
            return RL_ERR_OVERFLOW;
    }
    uint32_t packed, len;
    if (!visuald_read_u32_le(&r, &packed) || !visuald_read_u32_le(&r, &len))
        return RL_ERR_TRUNCATED;
    if (packed < 8 || !len) return RL_ERR_BAD_FORMAT;
    if (!visuald_has(&r, packed - 8)) return RL_ERR_TRUNCATED;
    r.size = r.pos + (packed - 8u);
    if (im->rgba_size > budget) return RL_ERR_OVERFLOW;
    if (!im->type) {
        /* Some encoders report the expanded canvas size for a BGR stream. */
        size_t bgr = im->rgba_size / 4 * 3;
        if (len != bgr && len != im->rgba_size) return RL_ERR_BAD_FORMAT;
        len = (uint32_t)bgr;
    }
    size_t index_bytes, total;
    if (!visuald_size_mul(im->region_count, sizeof(g00_block_t), &index_bytes) ||
        !visuald_size_add(index_bytes, len, &total) || total > budget - im->rgba_size)
        return RL_ERR_OVERFLOW;
    g00_block_t *blocks = im->alloc.alloc(im->alloc.user, total);
    if (!blocks) return RL_ERR_OUT_OF_MEMORY;
    uint8_t *buf = (uint8_t *)blocks + index_bytes;
    err = rl_unpack(r, buf, len, im->type ? 1u : 3u);
    if (err == RL_OK) {
        im->rgba = im->alloc.alloc(im->alloc.user, im->rgba_size);
        if (!im->rgba)
            err = RL_ERR_OUT_OF_MEMORY;
        else {
            /* Only tiled regions can leave pixels unwritten. */
            if (im->type == 2) memset(im->rgba, 0, im->rgba_size);
            visuald_reader raw = {buf, len, 0};
            err = render(im, raw, blocks);
        }
    }
    im->alloc.free(im->alloc.user, blocks);
    return err;
}
rl_result_t rl_g00_decode(rl_slice_t s, const rl_limits_t *limits, const rl_alloc_t *a,
                          rl_image_t *out) {
    rl_image_t tmp = {0};
    if (!out || !rl_allocator(a, &tmp.alloc) || (limits && limits->struct_size < sizeof *limits))
        return RL_ERR_INVALID_ARG;
    rl_result_t e = decode(s, limits ? *limits : rl_default_limits(), &tmp);
    if (e == RL_OK)
        *out = tmp;
    else
        rl_image_free(&tmp);
    return e;
}
