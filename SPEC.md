# visuald 0.1.1 specification

## Scope and build layout

visuald reads the RealLive layouts described in the [format reference](docs/formats.md).
It does not interpret scenario bytecode or encode resources.

The [RealLive library](include/visuald/reallive.h) declares 25 functions
with C linkage. Static and shared builds expose the same API. ABI version 1
keeps existing signatures, type layouts and result values. Check for the
SEEN extraction symbol you use at link time. Older ABI 1 libraries may lack
`rl_seen_extract_with_mask` or `rl_seen_extract_with_provider`.

The [core header](include/visuald/core.h) provides checked size arithmetic,
byte ranges and little-endian reads used by the format implementations.
It has no compiled library or RealLive dependency. Its
[inline functions](docs/api.md#core) leave the cursor and outputs unchanged
on failure.

The build-time dependencies are:

```text
rltool or application -> visuald::reallive -> visuald::core
core-only application ---------------------> visuald::core
```

`rltool` handles files and calls RealLive through its public API. Format
decoding, LZ expansion and allocator policy stay inside RealLive; they
are not services of the core. Public result layouts belong to the RealLive
ABI. Applications may read documented image and audio fields directly;
use the count, entry and find functions to inspect tables.

The `VISUALD_SHARED`, `VISUALD_BUILDING` and `VISUALD_API` macros control
the RealLive library's visibility; the inline helpers export no symbols.
The `visuald::visuald` target remains an alias of `visuald::reallive`.

## Calls and lifetimes

Calls are synchronous. Independent objects can be used concurrently.
Callers synchronize access to shared allocator and provider state. The RealLive
library performs no file I/O and reports input errors through `rl_result_t`.

An `rl_slice_t` borrows `size` readable bytes. A null pointer requires a
zero length. No terminator is required. Keep input immutable until the
call returns, or until the last use of any view into that input.

Initialize output objects to zero. Parse, probe, decode, archive open and
lookup operations leave outputs unchanged on failure. An owning result
has one owner. Release it before reuse with the
[matching function](docs/api.md). Cleanup accepts `NULL` and zeroed
objects and clears the object after release. Archive views borrow the
input and release no allocations.

## SEEN sources

Listing entries requires no external data. For decoding, the caller selects
an authorized source. After checking arguments, the provider interface
calls the supplied callback once, before parsing the entry. A callback
error ends the call. A successful read must supply exactly 256 bytes.
There is no fallback or content authentication.

The optional [file adapter](include/visuald_stdio.h) runs in the application
and uses the provider interface. It adds no library export. See the
[API reference](docs/api.md#decoding-seen-entries) for source errors.

## Limits

Passing `NULL` for limits selects the defaults. An explicit `rl_limits_t`
requires `struct_size >= sizeof(rl_limits_t)`. Zero limits are literal.
The default G00 width and height limit is 16,384 pixels each.
The default allocation budget is 256 MiB per call, excluding caller input.
It counts live requested bytes, not process memory or allocator overhead.
Arithmetic overflow or a request above the budget returns `RL_ERR_OVERFLOW`.

| Operation | Bytes charged |
| --- | --- |
| Gameexe parse | Fixed default budget. The input must fit before BOM removal. The remaining text and pair array must fit together. |
| G00 decode | RGBA data, unpacked stream, region descriptors and block index. Type 2 RGBA data also has a `UINT32_MAX` byte ceiling. |
| NWA decode | Two bytes per sample across all channels. |
| SEEN decode | Expanded code plus packed length minus eight bytes. The fixed 257-byte provider buffer is outside the allocation budget. |
| SEEN and OVK open | No allocation. Both validate the entire directory. |

The [format notes](docs/formats.md) define accepted layouts. A successful
probe establishes metadata only. It does not imply that decoding will fit
the budget or that the payload is valid.

## rltool

Each primary input must fit in memory and be smaller than 1 GiB
(1,073,741,824 bytes). The SEEN mask file is read separately, up to 257 bytes.
`info` uses heuristics. `verify` takes `g00`, `nwa` or `ovk` and one
or more files. It decodes images or audio, or validates the OVK directory
and signatures. Each line ends with the zero-based file index. Processing
continues after errors and any failure gives a nonzero exit status.

| Command | Output |
| --- | --- |
| `g00` | `prefix.ppm` for type 0, `prefix.pam` for type 1, `prefix_0.pam` and subsequent regions for type 2 |
| `nwa` | Interleaved 16-bit PCM in a WAV file |
| `ovk-extract` | One `ID.ogg` per entry in an existing directory |
| `seen-dump` | Expanded code for an archive ID (0–9999) or a standalone entry (`-`) |

Omitting `--mask FILE` from `seen-dump` returns 2. With otherwise valid
arguments, an unreadable mask or a size other than 256 bytes returns 1.

SEEN archive IDs take one to four decimal digits. Generated G00 and OVK
paths are limited to 4,095 bytes excluding the terminator. On Windows,
the tool uses narrow C runtime paths and arguments; filenames must be
representable in the active code page. Arbitrary Unicode paths are not
supported.

Output files are created exclusively. On a write or close error, the tool
tries to remove the incomplete file and reports cleanup failures. Earlier
files remain in place. Duplicate OVK IDs therefore cause a filename collision.
