#include "internal.h"
rl_result_t rl_unpack(visuald_reader r, uint8_t *dst, size_t len, size_t unit) {
    size_t pos = 0;
    while (pos < len) {
        uint8_t flags;
        if (!visuald_read_u8(&r, &flags)) return RL_ERR_TRUNCATED;
        for (unsigned bit = 1; bit < 256 && pos < len; bit *= 2) {
            if (flags & bit) {
                if (unit > len - pos) return RL_ERR_BAD_FORMAT;
                if (!visuald_has(&r, unit)) return RL_ERR_TRUNCATED;
                memcpy(dst + pos, r.data + r.pos, unit);
                pos += unit;
                r.pos += unit;
            } else {
                uint16_t d;
                if (!visuald_read_u16_le(&r, &d)) return RL_ERR_TRUNCATED;
                size_t back = (d >> 4) * unit, n = ((d & 15u) + (unit == 1 ? 2u : 1u)) * unit;
                if (!back || back > pos || n > len - pos) return RL_ERR_BAD_FORMAT;
                while (n--) {
                    dst[pos] = dst[pos - back];
                    ++pos;
                }
            }
        }
    }
    return RL_OK;
}
