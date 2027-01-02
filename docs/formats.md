# RealLive file formats

Offsets and lengths are in bytes unless specified. Integers are little-endian.
These notes describe the layouts accepted by visuald. See the
[format references](../CREDITS.md) and [coverage limits](validation.md).

## Gameexe.ini

The parser skips a leading UTF-8 BOM (`EF BB BF`) and splits lines at CR,
LF or CRLF. It ignores lines whose first byte after any spaces and tabs
is not `#`. A directive needs an `=` and at least one key byte after
`#` once trailing spaces and tabs are removed.

The first `=` separates key and value. Spaces and tabs are trimmed at both
ends. Quotes, further equals signs and the leading `#` survive. Values may
be empty. No transcoding or numeric conversion takes place.

Empty input returns `RL_ERR_TRUNCATED`. Embedded NUL, malformed directives
or a nonempty file without directives return `RL_ERR_BAD_FORMAT`.

## G00

The first five bytes hold the type (u8), width and height (u16 each).
Both dimensions must be positive. Type 2 adds a nonzero u32 region count
and a 24-byte record per region. Each record contains inclusive bounds
`x1, y1, x2, y2` (u32) within the canvas and two signed 32-bit origins.

Two u32 fields follow the header and any region records. The packed size
includes these eight bytes. The second field gives the expanded size.

| Type | LZ unit | Minimum match | Expanded data |
| --- | --- | --- | --- |
| 0 | BGR triple | 1 | Opaque pixels. The declared size may be 3 or 4 bytes per pixel. The stream always uses 3. |
| 1 | Byte | 2 | u16 palette size (1–256), BGRA entries, one byte per pixel indexing the palette |
| 2 | Byte | 2 | u32 region count matching the header, then offset and signed length pairs (32 bits each) |

LZ flag bits run low to high. A set bit copies one literal unit. A clear
bit reads a u16 word `d` and copies `(d & 15) + minimum` units from
`d >> 4` units back. The distance must be positive and within prior output.
Overlapping copies are allowed. Expansion stops at the requested size.

Type 2 offsets start at the beginning of the expanded data. Positive-length
blocks follow the table in order without overlap; gaps are allowed.
Zero length leaves a transparent region; its offset is ignored. A negative length refers to an
earlier positive-length block. Its offset and absolute length must match
exactly (`RL_ERR_BAD_FORMAT` otherwise).
Different bounds or origins return `RL_ERR_UNSUPPORTED`.

A block starts with subtype 1 (u8) and has a u16 tile count at offset 2.
Tiles start at byte 116. Each has a 92-byte header with relative x, y,
width and height (u16 at 0, 2, 6 and 8), followed by BGRA pixels. Tiles
must fit the region and consume the block exactly. Uncovered pixels remain
transparent. The decoder returns separate regions without compositing them.

## NWA

The 44-byte header starts with channel count (1 or 2) and depth (8 or 16),
both u16. The remaining fields are 32 bits each.

| Offset | Fields in order |
| --- | --- |
| 4, 8, 12, 16 | Sample rate, compression level, RLE flag, block count |
| 20, 24, 28 | Source PCM byte count, packed file size, sample count |
| 32, 36, 40 | Samples per block, samples in the final block, reserved |

Rate and PCM byte count must be positive. Samples count all channels and
must form whole frames. Level -1 (`0xffffffff`) stores raw PCM at byte 44.
Its sample count is derived from the PCM byte count. Signed 8-bit values are scaled
by 256 for 16-bit output.

Levels 0-5 accept RLE flags 0 and 1. The absolute u32 block offsets
start at byte 44. The first offset must be at or beyond the end of the
offset table; later offsets must increase strictly. All must be below
the packed size, which must fit the input. Each block starts with one
signed predictor seed per channel, followed by prediction codes read low
bit first. The seeds initialize the predictor and are not separate PCM
samples. The final block contains at least one frame and cannot exceed
a full block. Block totals must match the sample count. The reserved
field is ignored.

## Seen.txt

The directory contains 10,000 u32 offset/size pairs. Two zeros mark an
empty slot. Other entries must start at or beyond byte 80,000, have
positive length and fit the archive. `PACL` archives are rejected.

A standalone scenario has the same layout as a raw entry. The u32 header
size at 0 must be `0x1d0` and the compiler ID at 4 must be 10002.
The u32 fields at `0x20`, `0x24` and `0x28` give the stream offset,
expanded length and packed length. The stream must follow the header and
fit the entry. Expanded length must be positive and packed length must
exceed eight bytes. Decoding uses the [G00](#g00) byte convention for LZ.
Only expanded code is returned.

The [external mask](api.md#decoding-seen-entries) is 256 raw bytes with
no header or text encoding. The decoder cannot verify that it matches
the entry. Directory access does not require the mask.

## OVK

A nonzero u32 count precedes 16-byte rows. Each row contains four u32 fields
(length, absolute offset, ID and auxiliary size). The last field
is ignored. Each slice must follow the directory, fit the archive and
start with `OggS`. No CRC or audio payload checks are performed.
