# C API

The RealLive library is written in C11. The public headers also support
C++17. See the [CMake targets](../README.md#link-an-application).

## Core

[`<visuald/core.h>`](../include/visuald/core.h) provides inline functions
that return `bool`. They allocate no memory. Failure leaves the output and
cursor unchanged. Output pointers must refer to writable storage separate
from the reader and its input. A null output returns `false`.

- `visuald_size_add(a, b, out)` and `visuald_size_mul(a, b, out)` store a
  `size_t` sum or product. Overflow returns `false`.
- `visuald_range_fits(size, offset, length)` checks a byte range without
  adding its endpoints. An empty range at `size` fits.
- Initialize `visuald_reader` with a borrowed byte pointer, the readable
  byte count and the starting offset. Keep the bytes alive and immutable.
  `visuald_has(reader, n)` checks for at least `n` bytes at `pos`. A null
  reader, null data or an offset past the end fails even for zero bytes.
- `visuald_read_u8`, `visuald_read_u16_le`, `visuald_read_u32_le` and
  `visuald_read_i32_le` take a reader pointer and an output pointer of the
  corresponding integer type. They read 1, 2, 4 and 4 bytes respectively,
  advancing `pos` by that count on success. Multibyte values use little-endian
  order. Missing bytes return `false`.

## RealLive

Include [`<visuald/reallive.h>`](../include/visuald/reallive.h) or
`<visuald.h>`. When linking a Windows DLL without the CMake target, define
`VISUALD_SHARED` before including the header and link the import library.

Compare `rl_abi_version()` with `RL_ABI_VERSION` (1). See the
[specification](../SPEC.md) for symbol availability and call lifetimes.

## Reading data

In the calls below, `src` is an `rl_slice_t` borrowing the complete input.
All output pointers are required. Initialize result objects to zero;
read outputs only after `RL_OK`. On failure the outputs are unchanged.

### Gameexe.ini

- `rl_gameexe_parse(src, alloc, out)` creates an owning `rl_gameexe_t`
  with a copy of the input text (after a leading UTF-8 BOM, if present).
- `rl_gameexe_count(gx)` counts directives. Use
  `rl_gameexe_entry(gx, index, out_key, out_val)` for a zero-based index
  in file order.
- `rl_gameexe_find(gx, key, out_val)` returns the first exact byte match,
  including the leading `#`. An empty or missing key returns
  `RL_ERR_NOT_FOUND`.
- `rl_gameexe_free(gx)` releases the text and pair array. The key and
  value slices borrow that text and expire when it is released.

### G00

`rl_g00_probe(src, out_type, out_w, out_h)` reads the first five bytes;
it checks the type and dimensions, not the packed data.
`rl_g00_decode(src, limits, alloc, out)` produces an owning `rl_image_t`
with straight RGBA8 pixels. Release pixels and region descriptors together
with `rl_image_free(img)`.

Types 0 and 1 use contiguous rows of `image.width * 4` bytes and have
no region descriptors. For type 2, width and height describe the canvas,
not a composited image. Read each region at
`image.rgba + region.pixel_offset` with a stride of `region.width * 4`
bytes. Even duplicate regions occupy separate pixel spans. `rgba_size`
is the total number of pixel bytes.

### NWA

`rl_nwa_probe(src, out_ch, out_rate, out_frames)` checks the header and
compressed block directory when present, not the prediction codes.

`rl_nwa_decode(src, limits, alloc, out)` returns an owning `rl_audio_t`
with interleaved signed 16-bit PCM and `bits_per_sample = 16`.
The frame count is samples per channel; `sample_count = frame_count * channels`
counts all PCM samples. Release with `rl_audio_free(audio)`.

### SEEN and OVK

- `rl_seen_open(src, out)` validates the directory and returns a borrowed
  `rl_seen_t`. `rl_seen_get_raw(seen, id, out_raw)` returns an entry
  by ID (0-9999). An empty slot returns `RL_ERR_NOT_FOUND`. Neither call
  requires a mask. No destructor is needed.
- `rl_ovk_open(src, alloc, out)` validates the directory and returns a
  borrowed `rl_ovk_t`. `rl_ovk_count(ovk)` counts entries;
  `rl_ovk_entry(ovk, index, out_id, out_ogg)` returns an ID and slice
  by zero-based index. `rl_ovk_find(ovk, id, out_ogg)` returns the first
  matching ID's slice in directory order. `rl_ovk_free(ovk)` clears the view,
  not the input.

Both archive views allocate nothing and borrow the original bytes. Keep
the archive alive and immutable until the last use of any view or slice.

## Decoding SEEN entries

Pass a raw archive entry or a standalone scenario. Choose a mask source
you are authorized to use. A 256-byte mask can still produce incorrect
output even when decoding returns `RL_OK`.

The decoder borrows the entry for the call. With a valid source, an empty
entry returns `RL_ERR_TRUNCATED`. Pass a zeroed `rl_buffer_t` by address.
On success, the caller owns the decoded bytes and releases them with
`rl_buffer_free`. Failure leaves the output unchanged.

### From a file

Include [`<visuald_stdio.h>`](../include/visuald_stdio.h) and pass a
null-terminated path. The adapter opens that file in binary mode, reads
up to 257 bytes to detect excess data and closes the file before decoding.

On Windows, the adapter uses narrow C runtime paths in the active code
page. To handle other Unicode paths, open files in your application and
pass their bytes [from memory](#from-memory) or through a
[provider](#from-an-application).

For a nonempty path, the adapter distinguishes a missing file from denied
access only when the C runtime reports the cause. An open failure without
a recognized error code returns `RL_ERR_SOURCE_IO`.

```c
#include <visuald_stdio.h>

rl_result_t read_scenario(rl_slice_t archive, uint32_t id,
                          const char *path, rl_buffer_t *out)
{
    rl_seen_t seen = {0};
    rl_slice_t raw = {0};
    rl_result_t r = rl_seen_open(archive, &seen);
    if (r != RL_OK)
        return r;
    r = rl_seen_get_raw(&seen, id, &raw);
    if (r != RL_OK)
        return r;
    return rl_seen_extract_with_file(raw, path, NULL, NULL, out);
}
```

### From an application

Call `rl_seen_extract_with_provider(raw, provider, user, limits, alloc, out)`.
After argument validation, the `rl_seen_provider_t` callback runs once
with `user`, a temporary byte buffer of `RL_SEEN_MASK_SIZE + 1` bytes,
its capacity and a pointer to the byte count. Read until the source
ends or the buffer fills. Report the actual count, including any extra byte.
Return `RL_OK` or an error to propagate to the caller.

Keep the context alive during the call. The callback must release any
resources it opens and must not retain the buffer or count pointer.
The library does not retain the callback or its context.

### From memory

Use `rl_seen_extract_with_mask(raw, mask, limits, alloc, out)` for a borrowed
slice. A null mask pointer or a size other than `RL_SEEN_MASK_SIZE` (256)
returns `RL_ERR_INVALID_ARG`. The legacy `rl_seen_extract` validates arguments
and returns `RL_ERR_UNSUPPORTED` without allocating or changing the output.

## Options and errors

An image, audio result, Gameexe table or extracted buffer owns allocations.
Copying its struct does not create another owner: do not free both copies.
A slice copies only a pointer and a size, not the bytes. Keep its source
alive and immutable until the last read.

Pass `NULL` for the default allocator or supply all three callbacks with
`malloc`, `realloc` and `free` semantics, including alignment. Each owner
copies the callbacks and user pointer. Keep the context alive until release.
OVK validates the allocator even though it allocates nothing.

Start with `rl_default_limits()` before overriding individual
[limits](../SPEC.md#limits). Read result parameters only after `RL_OK` (0).
`rl_result_str` returns a static string (`"unknown"` for an unrecognized
result value). Count functions return `size_t` and yield zero for `NULL`.

| Result | Meaning |
| --- | --- |
| `RL_ERR_INVALID_ARG` | Missing pointer, invalid options or out-of-range SEEN ID |
| `RL_ERR_BAD_FORMAT` | Invalid structure |
| `RL_ERR_UNSUPPORTED` | Unsupported variant or legacy SEEN extraction |
| `RL_ERR_TRUNCATED` | Required bytes unavailable |
| `RL_ERR_OVERFLOW` | Arithmetic overflow or limit exceeded |
| `RL_ERR_NOT_FOUND` | Missing key or ID, empty slot, or zero-based index at or beyond the count |
| `RL_ERR_OUT_OF_MEMORY` | Allocation failed |
| `RL_ERR_SOURCE_MISSING` | No provider, null or empty path, or file reported missing |
| `RL_ERR_SOURCE_DENIED` | Provider or file system denied access |
| `RL_ERR_SOURCE_IO` | Other file open, read or close error |
| `RL_ERR_SOURCE_SIZE` | Provider or file returned a byte count other than 256 |
