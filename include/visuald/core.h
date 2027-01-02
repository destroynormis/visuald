#ifndef VISUALD_CORE_H
#define VISUALD_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* All operations leave outputs and the cursor unchanged on failure. */
static inline bool visuald_size_add(size_t a, size_t b, size_t *out) {
    if (!out || b > SIZE_MAX - a) return false;
    *out = a + b;
    return true;
}

static inline bool visuald_size_mul(size_t a, size_t b, size_t *out) {
    if (!out || (a && b > SIZE_MAX / a)) return false;
    *out = a * b;
    return true;
}

static inline bool visuald_range_fits(size_t size, size_t offset, size_t length) {
    return offset <= size && length <= size - offset;
}

/* Borrow size readable bytes. pos is the byte offset of the next read. */
typedef struct visuald_reader {
    const uint8_t *data;
    size_t size, pos;
} visuald_reader;

static inline bool visuald_has(const visuald_reader *r, size_t n) {
    /* A direct check keeps the cursor reads small when inlined by MSVC. */
    return r && r->data && r->pos <= r->size && n <= r->size - r->pos;
}

static inline bool visuald_read_u8(visuald_reader *r, uint8_t *out) {
    if (!out || !visuald_has(r, 1)) return false;
    *out = r->data[r->pos++];
    return true;
}

static inline bool visuald_read_u16_le(visuald_reader *r, uint16_t *out) {
    if (!out || !visuald_has(r, 2)) return false;
    const uint8_t *p = r->data + r->pos;
    *out = (uint16_t)(p[0] | ((unsigned)p[1] << 8));
    r->pos += 2;
    return true;
}

static inline bool visuald_read_u32_le(visuald_reader *r, uint32_t *out) {
    if (!out || !visuald_has(r, 4)) return false;
    const uint8_t *p = r->data + r->pos;
    *out = p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    r->pos += 4;
    return true;
}

static inline bool visuald_read_i32_le(visuald_reader *r, int32_t *out) {
    uint32_t v;
    if (!out || !visuald_read_u32_le(r, &v)) return false;
    *out = v <= INT32_MAX ? (int32_t)v : -1 - (int32_t)(UINT32_MAX - v);
    return true;
}

#endif
