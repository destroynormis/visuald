#include "internal.h"
#include <stdlib.h>

uint32_t rl_abi_version(void) { return RL_ABI_VERSION; }
const char *rl_result_str(rl_result_t r) {
    static const char *const names[] = {"OK",
                                        "invalid argument",
                                        "bad format",
                                        "unsupported",
                                        "truncated",
                                        "overflow",
                                        "not found",
                                        "out of memory",
                                        "SEEN source missing",
                                        "SEEN source access denied",
                                        "cannot read SEEN source",
                                        "SEEN source must contain exactly 256 bytes"};
    return (unsigned)r < sizeof names / sizeof *names ? names[r] : "unknown";
}
rl_limits_t rl_default_limits(void) {
    rl_limits_t limits = {sizeof(rl_limits_t), 16384, 268435456};
    return limits;
}
static void *allocate(void *u, size_t n) {
    (void)u;
    return malloc(n);
}
static void *resize(void *u, void *p, size_t n) {
    (void)u;
    return realloc(p, n);
}
static void release(void *u, void *p) {
    (void)u;
    free(p);
}
bool rl_allocator(const rl_alloc_t *src, rl_alloc_t *out) {
    const rl_alloc_t defaults = {allocate, resize, release, NULL};
    if (src && (!src->alloc || !src->realloc || !src->free)) return false;
    *out = src ? *src : defaults;
    return true;
}
void rl_buffer_free(rl_buffer_t *b) {
    if (!b) return;
    if (b->data) b->alloc.free(b->alloc.user, b->data);
    memset(b, 0, sizeof *b);
}
