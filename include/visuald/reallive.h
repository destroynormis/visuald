#ifndef VISUALD_REALLIVE_H
#define VISUALD_REALLIVE_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

/* These legacy visibility macros belong exclusively to the RealLive binary.
   Other modules must define their own import and export controls. */
#if defined(_WIN32) && defined(VISUALD_SHARED)
#  if defined(VISUALD_BUILDING)
#    define VISUALD_API __declspec(dllexport)
#  else
#    define VISUALD_API __declspec(dllimport)
#  endif
#elif defined(VISUALD_SHARED) && (defined(__GNUC__) || defined(__clang__))
#  define VISUALD_API __attribute__((visibility("default")))
#else
#  define VISUALD_API
#endif

#define RL_ABI_VERSION 1u

typedef enum rl_result {
    RL_OK = 0,
    RL_ERR_INVALID_ARG,
    RL_ERR_BAD_FORMAT,
    RL_ERR_UNSUPPORTED,
    RL_ERR_TRUNCATED,
    RL_ERR_OVERFLOW,
    RL_ERR_NOT_FOUND,
    RL_ERR_OUT_OF_MEMORY,
    RL_ERR_SOURCE_MISSING,
    RL_ERR_SOURCE_DENIED,
    RL_ERR_SOURCE_IO,
    RL_ERR_SOURCE_SIZE
} rl_result_t;

/* Borrowed bytes. No trailing NUL is required. */
typedef struct rl_slice {
    const uint8_t *data;
    size_t size;
} rl_slice_t;

typedef struct rl_alloc {
    void *(*alloc)(void *user, size_t size);
    void *(*realloc)(void *user, void *ptr, size_t new_size);
    void (*free)(void *user, void *ptr);
    void *user;
} rl_alloc_t;

/* Initialize with rl_default_limits() before overriding individual fields. */
typedef struct rl_limits {
    uint32_t struct_size;
    uint32_t max_image_dim;
    size_t max_alloc_bytes;
} rl_limits_t;

typedef struct rl_g00_region {
    uint32_t x, y, width, height;
    int32_t origin_x, origin_y;
    uint32_t pixel_offset; /* byte offset in rgba, packed region rows */
} rl_g00_region_t;

typedef struct rl_image {
    uint8_t type;
    uint32_t width;
    uint32_t height;
    uint8_t *rgba; /* straight RGBA8 (for Type 0/1: width*height*4) */
    size_t rgba_size;
    rl_g00_region_t *regions;
    size_t region_count;
    rl_alloc_t alloc;
} rl_image_t;

typedef struct rl_audio {
    uint16_t channels;
    uint16_t bits_per_sample;
    uint32_t sample_rate;
    uint32_t frame_count;
    int16_t *pcm;        /* interleaved PCM int16 */
    size_t sample_count; /* frame_count * channels */
    rl_alloc_t alloc;
} rl_audio_t;

/* Initialize outputs to zero. Free before reuse. Custom allocator must supply
   all three callbacks. Views expire when their owner is freed. */
typedef struct {
    rl_slice_t key, value;
} rl_pair_t;
typedef struct {
    rl_pair_t *pairs;
    size_t count;
    uint8_t *text;
    rl_alloc_t alloc;
} rl_gameexe_t;
/* Both archives borrow src. Keep its bytes alive and immutable. */
typedef struct {
    rl_slice_t src;
} rl_seen_t;
typedef struct {
    rl_slice_t src;
    size_t count;
} rl_ovk_t;
typedef struct {
    uint8_t *data;
    size_t size;
    rl_alloc_t alloc;
} rl_buffer_t;
VISUALD_API void rl_buffer_free(rl_buffer_t *buf);
VISUALD_API uint32_t rl_abi_version(void);
VISUALD_API const char *rl_result_str(rl_result_t r);
VISUALD_API rl_limits_t rl_default_limits(void);
/* Owns a copy. Keys include #. Values keep quotes. Exact first match. */
VISUALD_API rl_result_t rl_gameexe_parse(rl_slice_t src, const rl_alloc_t *alloc,
                                         rl_gameexe_t *out);
VISUALD_API size_t rl_gameexe_count(const rl_gameexe_t *gx);
VISUALD_API rl_result_t rl_gameexe_entry(const rl_gameexe_t *gx, size_t index, rl_slice_t *out_key,
                                         rl_slice_t *out_val);
VISUALD_API rl_result_t rl_gameexe_find(const rl_gameexe_t *gx, rl_slice_t key,
                                        rl_slice_t *out_val);
VISUALD_API void rl_gameexe_free(rl_gameexe_t *gx);
/* Probe reads dimensions only. Decode produces straight RGBA8. */
VISUALD_API rl_result_t rl_g00_probe(rl_slice_t src, uint8_t *out_type, uint32_t *out_w,
                                     uint32_t *out_h);
VISUALD_API rl_result_t rl_g00_decode(rl_slice_t src, const rl_limits_t *limits,
                                      const rl_alloc_t *alloc, rl_image_t *out);
VISUALD_API void rl_image_free(rl_image_t *img);
/* PCM output is signed 16-bit, interleaved. Frames count samples per channel. */
VISUALD_API rl_result_t rl_nwa_probe(rl_slice_t src, uint16_t *out_ch, uint32_t *out_rate,
                                     uint32_t *out_frames);
VISUALD_API rl_result_t rl_nwa_decode(rl_slice_t src, const rl_limits_t *limits,
                                      const rl_alloc_t *alloc, rl_audio_t *out);
VISUALD_API void rl_audio_free(rl_audio_t *audio);
VISUALD_API rl_result_t rl_seen_open(rl_slice_t src, rl_seen_t *out);
VISUALD_API rl_result_t rl_seen_get_raw(const rl_seen_t *seen, uint32_t id /* 0..9999 */,
                                        rl_slice_t *out_raw);
#define RL_SEEN_MASK_SIZE 256u
/* Read an authorized source up to EOF or capacity (RL_SEEN_MASK_SIZE + 1).
 * Set *count to the number of bytes written and return RL_OK, or return an
 * error. Do not retain dst or count. The extra byte detects excess data. */
typedef rl_result_t (*rl_seen_provider_t)(void *user, uint8_t *dst, size_t capacity, size_t *count);
/* After argument validation, call provider once with user. A null provider
 * returns RL_ERR_SOURCE_MISSING. Provider errors propagate. Any successful
 * count other than RL_SEEN_MASK_SIZE returns RL_ERR_SOURCE_SIZE. Ownership
 * and limits match rl_seen_extract_with_mask. Contents are not verified. */
VISUALD_API rl_result_t rl_seen_extract_with_provider(rl_slice_t raw_entry,
                                                      rl_seen_provider_t provider, void *user,
                                                      const rl_limits_t *limits,
                                                      const rl_alloc_t *alloc,
                                                      rl_buffer_t *out_decoded);
/* Borrow a standalone scenario or archive entry and an exact 256-byte mask
 * for this call. A null or incorrectly sized mask returns RL_ERR_INVALID_ARG.
 * Mask contents are not authenticated. On success release the owned output
 * with rl_buffer_free. On failure the output is unchanged. */
VISUALD_API rl_result_t rl_seen_extract_with_mask(rl_slice_t raw_entry, rl_slice_t mask,
                                                  const rl_limits_t *limits,
                                                  const rl_alloc_t *alloc,
                                                  rl_buffer_t *out_decoded);
/* Compatibility symbol. Valid arguments return RL_ERR_UNSUPPORTED without
 * allocation or output changes. No implicit mask is available. */
VISUALD_API rl_result_t rl_seen_extract(rl_slice_t raw_entry, const rl_limits_t *limits,
                                        const rl_alloc_t *alloc, rl_buffer_t *out_decoded);
VISUALD_API rl_result_t rl_ovk_open(rl_slice_t src, const rl_alloc_t *alloc, rl_ovk_t *out);
VISUALD_API size_t rl_ovk_count(const rl_ovk_t *ovk);
VISUALD_API rl_result_t rl_ovk_entry(const rl_ovk_t *ovk, size_t index, uint32_t *out_id,
                                     rl_slice_t *out_ogg);
VISUALD_API rl_result_t rl_ovk_find(const rl_ovk_t *ovk, uint32_t id, rl_slice_t *out_ogg);
VISUALD_API void rl_ovk_free(rl_ovk_t *ovk);
#ifdef __cplusplus
}
#endif
#endif
