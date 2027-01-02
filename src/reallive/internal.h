#ifndef RL_INTERNAL_H
#define RL_INTERNAL_H

#include <visuald/core.h>
#include <visuald/reallive.h>
#include <string.h>

bool rl_allocator(const rl_alloc_t *src, rl_alloc_t *out);
rl_result_t rl_unpack(visuald_reader r, uint8_t *dst, size_t len, size_t unit);
#endif
