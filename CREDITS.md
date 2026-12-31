# Format references

- Gameexe.ini lexical and directive syntax: RLdev's [lexer](https://raw.githubusercontent.com/eglaysher/rldev/master/src/rlc/iniLexer.mll) and [parser](https://raw.githubusercontent.com/eglaysher/rldev/master/src/rlc/iniParser.mly) (Haeleth, 2006; GPL-2.0-or-later).
- [Gameexe configuration overview](https://deepwiki.com/eglaysher/rldev/4.3-gameexe-configuration) (secondary reference).
- G00 region layout in `image.rs` from the [reallive 0.1.0 crate archive](https://static.crates.io/crates/reallive/reallive-0.1.0.crate).
- [K. Ueno, NWA file format](https://github.com/hasenbanck/nwa/blob/master/doc/fileformat.txt), hosted in the hasenbanck/nwa repository.
- [NWA field conventions](https://github.com/hasenbanck/nwa/blob/master/nwafile.go)
- [OVK directory layout](https://github.com/hasenbanck/nwatowav/blob/master/nwatowav.go)
- Scenario archive, header map and LZ parameters in `archive.rs`, `scenario.rs` and `compression.rs` in the [reallive 0.1.0 crate archive](https://static.crates.io/crates/reallive/reallive-0.1.0.crate).

## SEEN references and attribution

SEEN references include
the [reallive 0.1.0 crate](https://static.crates.io/crates/reallive/reallive-0.1.0.crate)
under [MPL-2.0](https://www.mozilla.org/en-US/MPL/2.0/) and
[RLVM 0.14](https://github.com/eglaysher/rlvm/blob/release-0.14/COPYING.TXT).
Part II of the RLVM license identifies libReallive as MIT-licensed.
RLVM as a whole uses GPL-3.0-or-later.

## libReallive permission notice

The following notice appears in
[RLVM 0.14, src/libreallive/compression.cc](https://github.com/eglaysher/rlvm/blob/release-0.14/src/libreallive/compression.cc).

```text
Copyright (c) 2006, 2007 Peter Jolly

Permission is hereby granted, free of charge, to any person
obtaining a copy of this software and associated documentation
files (the "Software"), to deal in the Software without
restriction, including without limitation the rights to use, copy,
modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS
BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Upstream license declarations

- The main [RLdev package](https://github.com/eglaysher/rldev/blob/master/COPYING), including all programs and most libraries and data files, is licensed under GPL-2.0-or-later. Textout and rlBabel use `LGPL-2.1-or-later` with a special exception described in COPYING.
- The [reallive Rust crate](https://github.com/xmoezzz/siglus_rs/blob/main/crates/reallive/Cargo.toml) inherits `MPL-2.0` from its [workspace](https://github.com/xmoezzz/siglus_rs/blob/main/Cargo.toml).
- The [hasenbanck/nwa Go library](https://github.com/hasenbanck/nwa/blob/master/LICENSE) by Nils Hasenbanck (2019) uses the MIT license. A separate license for K. Ueno's format document or its translation could not be verified.
- [hasenbanck/nwatowav](https://github.com/hasenbanck/nwatowav/blob/master/COPYING.txt) declares `GPL-3.0-or-later`.
