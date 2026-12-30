# C API

Include [`<visuald.h>`](../include/visuald.h). The header supports C11
and C++17. When linking a Windows DLL without the CMake target, define
`VISUALD_SHARED` before including the header and link the import library.

Compare `rl_abi_version()` with `RL_ABI_VERSION` (1). See the
[specification](../SPEC.md) for symbol availability and call lifetimes.

## Reading data

| Input | Operations | Result |
| --- | --- | --- |
| Gameexe.ini | `rl_gameexe_parse` copies the text. `rl_gameexe_count` counts directives. `rl_gameexe_entry` returns a key and value by index. | `rl_gameexe_find` returns the first exact match, including `#` in the key. All slices expire at `rl_gameexe_free`. |
| G00 | `rl_g00_probe` reads type, width and height. `rl_g00_decode` returns straight RGBA8. | `rl_image_free` releases pixels and region descriptors together. |
| NWA | `rl_nwa_probe` reports channels, sample rate and frames. `rl_nwa_decode` returns interleaved signed 16-bit PCM. | `sample_count = frame_count * channels`. Release with `rl_audio_free`. |
| SEEN | `rl_seen_open` borrows the archive. `rl_seen_get_raw` borrows an entry by ID (0–9999). Neither requires a mask. | Keep the archive alive while using either view. No destructor is needed. |
| OVK | `rl_ovk_open` borrows the archive. `rl_ovk_count` counts entries. `rl_ovk_entry` returns an ID and slice by index. | `rl_ovk_find` returns the first matching ID's slice in directory order. `rl_ovk_free` clears the view. Slices borrow the archive. |

G00 types 0 and 1 use contiguous rows of `image.width * 4` bytes. For
type 2, read each region at `image.rgba + region.pixel_offset` with a
stride of `region.width * 4` bytes. Even duplicate regions occupy separate
pixel spans within the image.

For SEEN, pass a raw entry or standalone scenario and an authorized mask
to `rl_seen_extract_with_mask`. Both slices are borrowed for the call.
A null mask pointer or a length other than `RL_SEEN_MASK_SIZE` (256)
returns `RL_ERR_INVALID_ARG`. The library cannot authenticate the mask.

```c
#include <visuald.h>

rl_result_t read_scenario(rl_slice_t archive, uint32_t id,
                          rl_slice_t mask, rl_buffer_t *out)
{
    rl_seen_t seen = {0};
    rl_slice_t raw = {0};
    rl_result_t r = rl_seen_open(archive, &seen);
    if (r != RL_OK)
        return r;
    r = rl_seen_get_raw(&seen, id, &raw);
    if (r != RL_OK)
        return r;
    return rl_seen_extract_with_mask(raw, mask, NULL, NULL, out);
}
```

Pass a zeroed `rl_buffer_t` by address. On success, the buffer is independent
of both inputs. Release it with `rl_buffer_free`. The compatibility function
`rl_seen_extract` validates arguments, then returns `RL_ERR_UNSUPPORTED`
without allocating or changing the output.

## Options and errors

Pass `NULL` for the default allocator or supply all three callbacks with
`malloc`-compatible alignment and semantics. Each owner copies the callbacks
and user pointer. Keep the context alive until release. OVK validates the
allocator even though it allocates nothing.

Start with `rl_default_limits()` before overriding individual
[limits](../SPEC.md#limits). Read result parameters only after `RL_OK` (0).
`rl_result_str` returns a static string. Count functions return `size_t`
and yield zero for `NULL`.

| Result | Meaning |
| --- | --- |
| `RL_ERR_INVALID_ARG` | Missing pointer, invalid options or out-of-range SEEN ID |
| `RL_ERR_BAD_FORMAT` | Invalid structure |
| `RL_ERR_UNSUPPORTED` | Unsupported variant or legacy SEEN extraction |
| `RL_ERR_TRUNCATED` | Required bytes unavailable |
| `RL_ERR_OVERFLOW` | Arithmetic overflow or limit exceeded |
| `RL_ERR_NOT_FOUND` | Missing key or ID, empty slot, or zero-based index at or beyond the count |
| `RL_ERR_OUT_OF_MEMORY` | Allocation failed |
