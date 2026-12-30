# RealLive layouts

All offsets are bytes, integers little-endian. See [references](../CREDITS.md).
See [validation coverage](validation.md) for tested variants.

## Gameexe.ini

Skip a leading UTF-8 BOM (`EF BB BF`) without transcoding. Accept CR, LF, CRLF. Ignore non-directive lines. Split a directive at the first
equals sign. Keep # and quotes, trim external spaces and tabs. Lookup is exact
and returns the first match. Content is bytes, typically Shift-JIS for Japanese
releases. Encoding cannot be inferred reliably. Embedded NUL is rejected.

## G00

At 0 is the type byte, at 1 and 3 are u16 width and height. Type 2 adds a u32
region count at 5, then 24 bytes per region (inclusive x1 y1 x2 y2 and signed
origin x y, each 32 bits). Two u32 fields follow: packed size including those
eight bytes, unpacked byte count. LZ flags are read low bit first. Set means
literal. Otherwise u16 >> 4 gives distance and low nibble plus minimum gives
length in units. Type 0 uses three-byte BGR units and minimum 1. Others use
bytes and minimum 2.

For Type 0 the expanded size may be three or four bytes per pixel.
In either case the stream holds BGR triples and the decoder emits opaque RGBA.

Type 1 stores u16 palette count, BGRA entries and byte indices. Type 2 stores
u32 count then u32 offset/length pairs in the expanded body. A supported region
block has subtype byte 1 at offset 0 and a u16 tile count at offset 2.
The first tile begins at offset 116; each tile has a 92-byte header and BGRA data. Relative x, y, w,
h are u16 at 0, 2, 6, 8. Output uses packed RGBA8 rows with transparent
gaps between tiles. Each region has a row stride of `region.width * 4` bytes.
Distinct payloads must be ordered and nonoverlapping.

A negative Type 2 length refers to an earlier block. Its offset and absolute
length must match that block exactly or decoding returns `RL_ERR_BAD_FORMAT`.
Different coordinates, dimensions or origins return `RL_ERR_UNSUPPORTED`.
An exact duplicate shares input storage but receives its own copy of the
decoded pixels. Successful decoding does not guarantee visual fidelity.

## NWA

44-byte header. u16 channels and depth at 0 and 2. u32 rate, compression,
RLE, blocks, source PCM byte size, file size, sample count, block samples,
last samples at 4..36 in steps of four. Offset 40 reserved. Level -1 stores
raw samples. Levels 0..5 use absolute u32 block offsets at 44, initial signed
sample per channel, then low-bit-first prediction codes. Sample count includes
all channels. Output is signed 16-bit PCM, interleaved. Eight-bit input is
treated as signed. Compressed levels accept RLE flags 0 and 1. Real-file
coverage for levels 1 through 5, RLE and 8-bit input remains unverified.

## Seen.txt

10,000 u32 offset/size pairs at zero. Two zero fields indicate an empty slot. Classic
standalone entries use u32 header size 0x1d0 at 0 and compiler 10002 at 4.
At 0x20, 0x24 and 0x28 are stream offset, expanded and packed lengths. The
index and raw entries can be read without a mask. Decoding requires an
external mask of exactly 256 bytes for either input form. The library
does not authenticate its contents. LZ uses the G00 byte convention.
The output contains only expanded code. Scenario execution is outside scope.

## OVK

u32 count followed by 16-byte rows of u32 length, absolute offset, id and
auxiliary size. OggS is checked at each slice start. No Ogg decoding or CRC
validation. Views borrow the original archive. Duplicate IDs resolve to
the first matching directory entry.
