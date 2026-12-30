# visuald v0.1.0 technical specification

visuald is a portable C11 library for reading visual novel resources and scenarios from caller-provided memory. The initial format support targets classic RealLive. The separate `rltool` program handles file I/O.
See [validation](docs/validation.md) for tested configurations and limits.

## Interface and ownership

- Provide static and shared builds, the installed CMake target
  `visuald::visuald` and one [public header](include/visuald.h) with C linkage
  for C++17. The header declares 24 public functions under ABI version 1.
  Check for `rl_seen_extract_with_mask` at link time. The ABI version alone
  does not guarantee that the symbol is available.
- Accept immutable byte slices with explicit lengths. Keep parsing synchronous
  and independent objects usable concurrently without mutable global state.
- Return `RL_OK` or an appropriate `RL_ERR_*` code for parsing and decoding.
  Never terminate the host process on input errors.
- Zero-initialize outputs. Release owned objects with their matching cleanup
  functions before reuse. Retain allocator callbacks and context for the
  lifetime of each allocation. See [API contracts](docs/api.md).

## Format requirements

| Input | Required behavior |
| --- | --- |
| Gameexe.ini | Copy directives, preserve raw values and return the first exact key match. Skip a leading UTF-8 BOM. |
| G00 | Decode types 0, 1 and 2 to straight RGBA8. Preserve Type 2 placement and origins. Use byte offsets and four bytes per region pixel. |
| NWA | Decode mono or stereo raw PCM (level -1) and compressed levels 0 through 5 to interleaved signed 16-bit PCM. |
| Seen.txt | Read 10,000 slots without a mask. Require a caller-supplied 256-byte mask to decode an archive entry or standalone scenario. |
| OVK | Validate the directory and OggS markers. Return borrowed Ogg slices by index or first matching ID. |

[Format details](docs/formats.md) define supported layouts and exceptions.
The CLI must support inspection, configuration lookup, PPM/PAM image export,
WAV export, scenario listing and extraction, and OVK listing and extraction.
Require `--mask FILE256` for `seen-dump`. Keep the original mask, keys and
game assets out of source and binary distributions. Use synthetic fixtures
in public tests. See the [README](README.md) for commands.

Scenario execution, graphics and audio playback, Vorbis decoding, text
transcoding, asset encoding, additional encryption layers, embedded JPEG,
GAN, ANM, PDT, OMV, AVG32 and SiglusEngine are outside v0.1. KOE and NWK
are also outside scope.

## Implementation constraints

- Use standard C11 without compiler extensions or external runtime libraries.
  Keep filesystem access and console output outside the library.
- Read little-endian fields explicitly with fixed-width types. Check remaining
  bytes, offsets and size arithmetic before access or allocation. Avoid
  unaligned typed loads, variable-length arrays and CPU-specific release flags.
- Initialize limits with `rl_default_limits()`. Defaults allow 16,384 pixels
  per dimension and 256 MiB per decode including scratch space.
- Use CMake 3.20 or later and CTest. Require clean builds with GCC and Clang
  (`-std=c11 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror`)
  and MSVC (`/std:c11 /W4 /WX`).

## Platform targets and verification

Target Linux x86-64 and AArch64 with GCC and Clang, and Windows x86-64
with MSVC and MinGW-w64 UCRT GCC or Clang. See the [CI workflow](.github/workflows/ci.yml)
for automated checks and [validation](docs/validation.md) for measured results.

Test static and shared builds, the C++17 header, installed CMake consumers
and the CLI. Cover empty, truncated and malformed inputs, invalid offsets,
oversized dimensions and counts, and allocation failures. Run CTest with
Clang ASan and UBSan on Linux and exercise the decoder fuzz target for at
least ten minutes.

Use synthetic scenarios in public tests. For authorized reference files,
check configuration lookup and Ogg playback, compare G00 pixels, transparency
and region placement, and verify NWA samples and WAV playback. Report
structural checks separately from pixel, sample and playback comparisons.
See [format references and notices](CREDITS.md).
