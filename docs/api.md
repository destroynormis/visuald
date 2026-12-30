# API contracts

Include `<visuald.h>`. ABI version 1 provides C linkage in C++17.
Use independent objects across threads and synchronize shared mutable state
in custom allocators. All parsing is synchronous.

## Inputs and ownership

- A slice is a pointer plus byte count. It need not end in NUL. A null data
  pointer is valid only for an empty slice. Keep all referenced bytes
  readable and immutable during use.
- Zero-initialize outputs and free successful owning outputs before reuse.
  Failed parses leave outputs unchanged. Do not shallow-copy an owning object.
- Gameexe copies the source. Entry and lookup results borrow that copy until
  rl_gameexe_free. Keys include #. Numeric values are raw text.
- Images and audio own their decoded buffers. Release them with rl_image_free
  and rl_audio_free. Type 2 region data starts at
  `image.rgba + region.pixel_offset`. The row stride is `region.width * 4`
  bytes. Each duplicate has a separate output span. PCM sample_count counts individual
  int16_t values and frame_count counts time steps.
- Seen and OVK views borrow the original archive. Keep it alive for every
  returned slice. OVK accepts an allocator for API consistency and allocates
  nothing. rl_ovk_free clears the view. Seen requires no destructor.
  `rl_seen_extract_with_mask` creates a separate buffer released by `rl_buffer_free`.
- All free functions accept NULL and zeroed objects. Pass NULL for the default
  allocator. Otherwise provide all three callbacks with malloc-compatible
  alignment and lifetime. Objects retain a copy of callbacks and user pointer.
  Keep the user context alive until release.
- Initialize options with rl_default_limits(). Defaults are 16,384 pixels
  per dimension and 256 MiB of allocation per decode, including scratch space.

## Public functions

Compare `rl_abi_version()` with the header's `RL_ABI_VERSION` (1).
Count functions return a `size_t` directly. Cleanup functions return void.

| Format | Read or inspect | Result and lifetime |
| --- | --- | --- |
| Gameexe.ini | `rl_gameexe_parse` copies input. `rl_gameexe_count` counts pairs. `rl_gameexe_entry` reads a pair by index. | `rl_gameexe_find` returns the first exact match. Include `#` in the key. Values retain quotes. All pair slices expire at `rl_gameexe_free`. |
| G00 | `rl_g00_probe` reports type and dimensions. `rl_g00_decode` produces straight RGBA8. | Types 0 and 1 use four bytes per pixel. Type 2 stores packed region rows. Release pixels and regions together with `rl_image_free`. |
| NWA | `rl_nwa_probe` reports channels, sample rate and frames. `rl_nwa_decode` produces interleaved signed 16-bit PCM. | `sample_count = frame_count * channels`. Consume PCM before `rl_audio_free`. |
| Classic SEEN | `rl_seen_open` borrows the archive. `rl_seen_get_raw` returns a borrowed entry for an ID from 0 through 9999. | `rl_seen_extract_with_mask` accepts a raw entry or standalone scenario. Release the independent decoded buffer with `rl_buffer_free`. |
| OVK | `rl_ovk_open` borrows the archive. `rl_ovk_count` counts entries. `rl_ovk_entry` reads an ID and Ogg slice by index. | `rl_ovk_find` looks up an Ogg slice by ID. Keep archive bytes alive while using slices. `rl_ovk_free` clears the view. |

## Classic SEEN extraction

`rl_seen_open` and `rl_seen_get_raw` require no mask. To decode an entry
or a standalone scenario, call
`rl_seen_extract_with_mask(raw_entry, mask, limits, alloc, out_decoded)`.
Both input slices are borrowed for the call. Keep them readable and immutable.
Supply only mask data you are authorized to use.

- `mask.data` must be non-null and `mask.size` must equal
  `RL_SEEN_MASK_SIZE` (256 bytes). Otherwise the result is
  `RL_ERR_INVALID_ARG`. The library does not authenticate the mask.
- Pass `NULL` for default limits or allocator. The expanded output and
  temporary payload together must fit `max_alloc_bytes` or the function
  returns `RL_ERR_OVERFLOW`.
- Pass a zeroed `rl_buffer_t` by address. On success, release it with
  `rl_buffer_free`. Failure leaves the output unchanged.

The legacy `rl_seen_extract` symbol validates arguments and returns
`RL_ERR_UNSUPPORTED` for valid calls without allocating or changing the
output. Migrate callers to the explicit-mask function. ABI version 1 alone
does not guarantee the new symbol is present in an older library.

## Return codes

For functions returning `rl_result_t`, read outputs only after `RL_OK` (0).
`rl_result_str` returns a static diagnostic. Do not free it.
A successful probe does not guarantee successful decoding.

| Result | Meaning |
| --- | --- |
| `RL_ERR_INVALID_ARG` | Missing pointer or inconsistent options |
| `RL_ERR_BAD_FORMAT` | Invalid structure |
| `RL_ERR_UNSUPPORTED` | Recognized but unsupported variant |
| `RL_ERR_TRUNCATED` | Expected bytes unavailable |
| `RL_ERR_OVERFLOW` | Overflow or configured limit exceeded |
| `RL_ERR_NOT_FOUND` | Absent key or slot |
| `RL_ERR_OUT_OF_MEMORY` | Allocation failed |

With valid arguments, `rl_gameexe_entry` and `rl_ovk_entry` return
`RL_ERR_NOT_FOUND` for a zero-based index at or beyond the count.
`rl_ovk_find` returns `RL_OK` and the first matching slice in directory
order, or `RL_ERR_NOT_FOUND` for an absent ID. It propagates entry errors.
`rl_ovk_count(NULL)` returns zero.

## C11 examples

These examples take caller-owned input slices. The first prints
a borrowed caption by byte count. The second transfers an owned buffer to
the caller, who must pass a zeroed output and call `rl_buffer_free` on success.

```c
#include <visuald.h>
#include <stdio.h>

rl_result_t print_caption(rl_slice_t ini)
{
    static const uint8_t key[] = "#CAPTION";
    rl_gameexe_t gx = {0};
    rl_slice_t value = {0};
    rl_result_t r = rl_gameexe_parse(ini, NULL, &gx);
    if (r != RL_OK)
        return r;
    r = rl_gameexe_find(&gx, (rl_slice_t){key, sizeof key - 1}, &value);
    if (r == RL_OK && value.size)
        fwrite(value.data, 1, value.size, stdout);
    rl_gameexe_free(&gx);
    return r; /* Reports parsing and lookup status only. */
}

rl_result_t read_scenario(rl_slice_t archive, uint32_t id,
                          rl_slice_t mask, rl_buffer_t *out)
{
    rl_seen_t seen = {0};
    rl_slice_t raw = {0};
    rl_limits_t limits = rl_default_limits();
    rl_result_t r = rl_seen_open(archive, &seen);
    if (r != RL_OK)
        return r;
    r = rl_seen_get_raw(&seen, id, &raw);
    if (r != RL_OK)
        return r;
    return rl_seen_extract_with_mask(raw, mask, &limits, NULL, out);
}
```
