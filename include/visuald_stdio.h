#ifndef VISUALD_STDIO_H
#define VISUALD_STDIO_H

#include "visuald.h"
#include <errno.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Internal callback for rl_seen_extract_with_file. Its context points to
 * the wrapper's path parameter, not to the path string itself. */
static inline rl_result_t rl_seen_stdio_read(void *user, uint8_t *dst, size_t capacity,
                                             size_t *count) {
    if (!user || !dst || !count) return RL_ERR_INVALID_ARG;
    const char *path = *(const char *const *)user;
    if (!path || !*path) return RL_ERR_SOURCE_MISSING;
    FILE *file = NULL;
#ifdef _MSC_VER
    int error = fopen_s(&file, path, "rb");
#else
    /* C11 does not require fopen to set errno. Discard stale errors so
     * an unclassified open failure returns RL_ERR_SOURCE_IO. */
    errno = 0;
    file = fopen(path, "rb");
    int error = errno;
#endif
    if (!file) {
#ifdef ENOENT
        if (error == ENOENT) return RL_ERR_SOURCE_MISSING;
#endif
#ifdef EACCES
        if (error == EACCES) return RL_ERR_SOURCE_DENIED;
#endif
        (void)error;
        return RL_ERR_SOURCE_IO;
    }
    *count = fread(dst, 1, capacity, file);
    int failed = ferror(file);
    if (fclose(file) != 0 || failed) return RL_ERR_SOURCE_IO;
    return RL_OK;
}

/* Read only the caller-selected binary file. Close it before decoding. */
static inline rl_result_t rl_seen_extract_with_file(rl_slice_t raw_entry, const char *path,
                                                    const rl_limits_t *limits,
                                                    const rl_alloc_t *alloc,
                                                    rl_buffer_t *out_decoded) {
    return rl_seen_extract_with_provider(raw_entry, rl_seen_stdio_read, &path, limits, alloc,
                                         out_decoded);
}

#ifdef __cplusplus
}
#endif
#endif
