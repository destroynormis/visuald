#ifndef RL_INTERNAL_H
#define RL_INTERNAL_H
#include "visuald.h"
#include <stdbool.h>
#include <string.h>

typedef struct { const uint8_t *data; size_t size, pos; } rl_reader_t;
static inline bool rl_add(size_t a, size_t b, size_t *out) {
    if (!out || b > SIZE_MAX - a) return false;
    *out = a + b;
    return true;
}
static inline bool rl_mul(size_t a, size_t b, size_t *out) {
    if (!out || (a && b > SIZE_MAX / a)) return false;
    *out = a * b;
    return true;
}
static inline bool rl_has(const rl_reader_t *r, size_t n) {
    return r && r->data && r->pos <= r->size && n <= r->size - r->pos;
}
static inline bool rl_read_u8(rl_reader_t *r, uint8_t *out) {
    if (!out || !rl_has(r,1)) return false;
    *out = r->data[r->pos++];
    return true;
}
static inline bool rl_read_u16_le(rl_reader_t *r, uint16_t *out) {
    if (!out || !rl_has(r,2)) return false;
    const uint8_t *p = r->data + r->pos;
    *out = (uint16_t)(p[0] | ((unsigned)p[1] << 8));
    r->pos += 2;
    return true;
}
static inline bool rl_read_u32_le(rl_reader_t *r, uint32_t *out) {
    if (!out || !rl_has(r,4)) return false;
    const uint8_t *p = r->data + r->pos;
    *out = p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
    r->pos += 4;
    return true;
}
static inline bool rl_read_i32_le(rl_reader_t *r, int32_t *out) {
    uint32_t v;
    if (!out || !rl_read_u32_le(r,&v)) return false;
    *out = v <= INT32_MAX ? (int32_t)v : -1 - (int32_t)(UINT32_MAX-v);
    return true;
}
bool rl_allocator(const rl_alloc_t *src, rl_alloc_t *out);
rl_result_t rl_unpack(rl_reader_t r,uint8_t *dst,size_t len,size_t unit);
#endif
